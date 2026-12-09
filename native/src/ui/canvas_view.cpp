#include "ui/canvas_view.h"

#include "domain/compositor.h"
#include "domain/numeric.h"
#include "domain/picture_limits.h"

#include <QFile>
#include <QImage>
#include <QKeyEvent>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QTabletEvent>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <rhi/qrhi.h>
#include <vector>

using namespace Qt::StringLiterals;

namespace click::ui {

namespace {

using domain::PixelRect;
using domain::tileSize;
using domain::toSize;

constexpr int verticesPerTile = 6;
constexpr int floatsPerVertex = 4;
// std140: a matriz (64 bytes) e o tamanho do xadrez, arredondados a 16
constexpr quint32 uniformBytes = 80;
constexpr float checkerSide = 8;
// o Ctrl + roda do 1.x: cada passo da roda é um pouco de zoom
constexpr double wheelZoomBase = 1.002;
// o cinza em volta da figura
QColor around()
{
    return QColor::fromRgbF(0.16F, 0.16F, 0.17F);
}

QShader shaderFrom(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QShader::fromSerialized(file.readAll());
}

// Os pixels de alfa reto de area, pré-multiplicados para o filtro de textura.
QImage premultiplied(const domain::RgbaImage &pixels)
{
    QImage image(pixels.width(), pixels.height(), QImage::Format_RGBA8888_Premultiplied);
    const auto bytes = pixels.bytes();
    const std::size_t rowBytes = toSize(pixels.width()) * domain::bytesPerPixel;
    for (int y = 0; y < pixels.height(); ++y) {
        const std::span line(image.scanLine(y), rowBytes);
        const auto source = bytes.subspan(toSize(y) * rowBytes, rowBytes);
        for (std::size_t at = 0; at < rowBytes; at += domain::bytesPerPixel) {
            const unsigned alpha = source[at + 3];
            for (std::size_t channel = 0; channel < 3; ++channel) {
                line[at + channel] = static_cast<uchar>((source[at + channel] * alpha + 127) / 255);
            }
            line[at + 3] = static_cast<uchar>(alpha);
        }
    }
    return image;
}

} // namespace

// Tudo o que mora na GPU. Só este arquivo conhece a QRhi.
struct CanvasView::Gpu {
    struct Tile {
        PixelRect area;
        std::unique_ptr<QRhiTexture> texture;
        std::unique_ptr<QRhiShaderResourceBindings> smooth;
        std::unique_ptr<QRhiShaderResourceBindings> sharp;
    };

    QRhi *rhi = nullptr;
    std::unique_ptr<QRhiBuffer> vertices;
    std::unique_ptr<QRhiBuffer> uniforms;
    std::unique_ptr<QRhiSampler> smoothSampler;
    std::unique_ptr<QRhiSampler> sharpSampler;
    std::unique_ptr<QRhiShaderResourceBindings> layout;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline;
    std::vector<Tile> tiles;

    void createPipeline(QRhiRenderPassDescriptor *pass)
    {
        uniforms.reset(
            rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, uniformBytes));
        uniforms->create();
        // menor que 1:1 mistura pixels e usa as versões reduzidas; maior, mostra os pixels como são
        smoothSampler.reset(rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear,
            QRhiSampler::Linear, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
        smoothSampler->create();
        sharpSampler.reset(rhi->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest,
            QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
        sharpSampler->create();

        // só a forma das ligações; cada tile tem as suas, com a textura dele
        layout.reset(rhi->newShaderResourceBindings());
        layout->setBindings(
            {QRhiShaderResourceBinding::uniformBuffer(0,
                 QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage,
                 uniforms.get()),
                QRhiShaderResourceBinding::sampledTexture(
                    1, QRhiShaderResourceBinding::FragmentStage, nullptr, smoothSampler.get())});
        layout->create();

        pipeline.reset(rhi->newGraphicsPipeline());
        pipeline->setShaderStages(
            {{QRhiShaderStage::Vertex, shaderFrom(u":/canvas/canvas.vert.qsb"_s)},
                {QRhiShaderStage::Fragment, shaderFrom(u":/canvas/canvas.frag.qsb"_s)}});
        QRhiVertexInputLayout input;
        input.setBindings({{floatsPerVertex * sizeof(float)}});
        input.setAttributes({{0, 0, QRhiVertexInputAttribute::Float2, 0},
            {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)}});
        pipeline->setVertexInputLayout(input);
        pipeline->setShaderResourceBindings(layout.get());
        pipeline->setRenderPassDescriptor(pass);
        pipeline->create();
    }

    // Uma textura por tile da figura, e os vértices de todos, em pixels da figura.
    void createTiles(int width, int height, QRhiResourceUpdateBatch *updates)
    {
        tiles.clear();
        std::vector<float> corners;
        for (int top = 0; top < height; top += tileSize) {
            for (int left = 0; left < width; left += tileSize) {
                Tile tile;
                tile.area = {.left = left,
                    .top = top,
                    .right = std::min(left + tileSize, width),
                    .bottom = std::min(top + tileSize, height)};
                tile.texture.reset(rhi->newTexture(QRhiTexture::RGBA8,
                    QSize(tile.area.width(), tile.area.height()), 1,
                    QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
                tile.texture->create();
                tile.smooth.reset(bindingsFor(tile.texture.get(), smoothSampler.get()));
                tile.sharp.reset(bindingsFor(tile.texture.get(), sharpSampler.get()));
                const auto l = static_cast<float>(tile.area.left);
                const auto t = static_cast<float>(tile.area.top);
                const auto r = static_cast<float>(tile.area.right);
                const auto b = static_cast<float>(tile.area.bottom);
                corners.insert(corners.end(),
                    {l, t, 0, 0, r, t, 1, 0, l, b, 0, 1, l, b, 0, 1, r, t, 1, 0, r, b, 1, 1});
                tiles.push_back(std::move(tile));
            }
        }
        vertices.reset(rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer,
            static_cast<quint32>(corners.size() * sizeof(float))));
        vertices->create();
        updates->uploadStaticBuffer(vertices.get(), corners.corners());
    }

    QRhiShaderResourceBindings *bindingsFor(QRhiTexture *texture, QRhiSampler *sampler) const
    {
        QRhiShaderResourceBindings *bindings = rhi->newShaderResourceBindings();
        bindings->setBindings(
            {QRhiShaderResourceBinding::uniformBuffer(0,
                 QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage,
                 uniforms.get()),
                QRhiShaderResourceBinding::sampledTexture(
                    1, QRhiShaderResourceBinding::FragmentStage, texture, sampler)});
        bindings->create();
        return bindings;
    }

    // Compõe de novo a parte de area em cada tile que ela toca e manda para a GPU.
    void upload(
        const domain::Document &picture, const PixelRect &area, QRhiResourceUpdateBatch *updates)
    {
        for (Tile &tile : tiles) {
            const PixelRect part = tile.area.intersected(area);
            if (part.isEmpty()) {
                continue;
            }
            QRhiTextureSubresourceUploadDescription description(
                premultiplied(domain::composite(picture, part)));
            description.setDestinationTopLeft(
                QPoint(part.left - tile.area.left, part.top - tile.area.top));
            updates->uploadTexture(tile.texture.get(),
                QRhiTextureUploadDescription(QRhiTextureUploadEntry(0, 0, description)));
            updates->generateMips(tile.texture.get());
        }
    }
};

CanvasView::CanvasView(QWidget *parent)
    : QRhiWidget(parent)
    , m_gpu(std::make_unique<Gpu>())
{
    setObjectName(u"canvas"_s);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(false);
    setAttribute(Qt::WA_AcceptTouchEvents, false);
}

CanvasView::~CanvasView() = default;

void CanvasView::showPicture(const domain::Document &picture)
{
    m_picture = picture;
    m_viewport.setPicture(picture.width(), picture.height());
    m_rebuild = true;
    m_dirty.reset();
    Q_EMIT zoomChanged(m_viewport.zoom());
    update();
}

void CanvasView::updatePicture(
    const domain::Document &picture, std::optional<domain::PixelRect> area)
{
    if (!m_picture.has_value() || picture.width() != m_picture->width()
        || picture.height() != m_picture->height()) {
        showPicture(picture);
        return;
    }
    m_picture = picture;
    if (area.has_value()) {
        markDirty(*area);
    }
}

void CanvasView::markDirty(const domain::PixelRect &area)
{
    m_dirty = m_dirty.has_value() ? m_dirty->united(area) : area;
    update();
}

void CanvasView::stepZoom(int direction)
{
    if (const auto next = Viewport::nextZoom(m_viewport.zoom(), direction); next.has_value()) {
        setZoom(*next);
    }
}

void CanvasView::setZoom(double zoom)
{
    m_viewport.zoomAt(zoom, {.x = width() / 2.0, .y = height() / 2.0});
    viewMoved();
}

void CanvasView::fitPicture()
{
    m_viewport.fit();
    viewMoved();
}

void CanvasView::actualSize()
{
    setZoom(1);
}

void CanvasView::centerOn(QPointF picturePoint)
{
    const domain::Point now = m_viewport.toView({.x = picturePoint.x(), .y = picturePoint.y()});
    m_viewport.panBy({.x = width() / 2.0 - now.x, .y = height() / 2.0 - now.y});
    viewMoved();
}

void CanvasView::viewMoved()
{
    Q_EMIT zoomChanged(m_viewport.zoom());
    update();
}

QPointF CanvasView::toPicture(QPointF viewPoint) const
{
    const domain::Point at = m_viewport.toPicture({.x = viewPoint.x(), .y = viewPoint.y()});
    return {at.x, at.y};
}

void CanvasView::initialize(QRhiCommandBuffer *commands)
{
    static_cast<void>(commands);
    if (m_gpu->rhi != rhi()) {
        m_gpu = std::make_unique<Gpu>();
        m_gpu->rhi = rhi();
        m_gpu->createPipeline(renderTarget()->renderPassDescriptor());
        m_rebuild = m_picture.has_value();
    }
}

void CanvasView::render(QRhiCommandBuffer *commands)
{
    Gpu &gpu = *m_gpu;
    QRhiResourceUpdateBatch *updates = gpu.rhi->nextResourceUpdateBatch();
    if (m_picture.has_value()) {
        const PixelRect whole {
            .left = 0, .top = 0, .right = m_picture->width(), .bottom = m_picture->height()};
        if (m_rebuild) {
            gpu.createTiles(m_picture->width(), m_picture->height(), updates);
            gpu.upload(*m_picture, whole, updates);
            m_rebuild = false;
            m_dirty.reset();
        } else if (m_dirty.has_value()) {
            gpu.upload(*m_picture, m_dirty->intersected(whole), updates);
            m_dirty.reset();
        }
    }

    const QSize pixels = renderTarget()->pixelSize();
    const double ratio = pixels.width() / std::max(1.0, static_cast<double>(width()));
    QMatrix4x4 transform = gpu.rhi->clipSpaceCorrMatrix();
    transform.ortho(0, static_cast<float>(width()), static_cast<float>(height()), 0, -1, 1);
    const domain::Point origin = m_viewport.origin();
    transform.translate(static_cast<float>(origin.x), static_cast<float>(origin.y));
    transform.scale(static_cast<float>(m_viewport.zoom()));
    std::array<float, uniformBytes / sizeof(float)> uniform {};
    std::memcpy(uniform.data(), transform.constData(), 16 * sizeof(float));
    uniform[16] = checkerSide * static_cast<float>(ratio);
    updates->updateDynamicBuffer(gpu.uniforms.get(), 0, uniformBytes, uniform.data());

    commands->beginPass(renderTarget(), around(), {1.0F, 0}, updates);
    if (m_picture.has_value() && !gpu.tiles.empty()) {
        commands->setGraphicsPipeline(gpu.pipeline.get());
        commands->setViewport(QRhiViewport(
            0, 0, static_cast<float>(pixels.width()), static_cast<float>(pixels.height())));
        const QRhiCommandBuffer::VertexInput input(gpu.vertices.get(), 0);
        commands->setVertexInput(0, 1, &input);
        // de perto os pixels aparecem como quadrados; de longe, misturados
        const bool sharp = m_viewport.zoom() * ratio >= 1;
        const domain::Rect visible = m_viewport.visiblePicture();
        for (std::size_t index = 0; index < gpu.tiles.size(); ++index) {
            const Gpu::Tile &tile = gpu.tiles[index];
            if (tile.area.right <= visible.left || tile.area.left >= visible.right
                || tile.area.bottom <= visible.top || tile.area.top >= visible.bottom) {
                continue;
            }
            commands->setShaderResources(sharp ? tile.sharp.get() : tile.smooth.get());
            commands->draw(verticesPerTile, 1, static_cast<quint32>(index * verticesPerTile));
        }
    }
    commands->endPass();
    Q_EMIT frameShown();
}

void CanvasView::releaseResources()
{
    m_gpu = std::make_unique<Gpu>();
}

void CanvasView::resizeEvent(QResizeEvent *event)
{
    m_viewport.setView(width(), height());
    QRhiWidget::resizeEvent(event);
}

void CanvasView::startPan(QPointF at)
{
    m_panning = true;
    m_panFrom = at;
    setCursor(Qt::ClosedHandCursor);
}

void CanvasView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::MiddleButton || (event->button() == Qt::LeftButton && m_spaceHeld)) {
        startPan(event->position());
        return;
    }
    if (event->button() == Qt::LeftButton && m_picture.has_value()) {
        m_drawing = true;
        Q_EMIT penPressed(toPicture(event->position()), 1);
    }
}

void CanvasView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        const QPointF delta = event->position() - m_panFrom;
        m_panFrom = event->position();
        m_viewport.panBy({.x = delta.x(), .y = delta.y()});
        update();
        return;
    }
    if (m_drawing) {
        Q_EMIT penMoved(toPicture(event->position()), 1);
    }
}

void CanvasView::mouseReleaseEvent(QMouseEvent *event)
{
    static_cast<void>(event);
    if (m_panning) {
        m_panning = false;
        setCursor(m_spaceHeld ? Qt::OpenHandCursor : Qt::ArrowCursor);
        return;
    }
    if (m_drawing) {
        m_drawing = false;
        Q_EMIT penReleased();
    }
}

void CanvasView::tabletEvent(QTabletEvent *event)
{
    // sem aceitar, o Qt repete o evento como mouse, e a pressão se perde
    event->accept();
    switch (event->type()) {
    case QEvent::TabletPress:
        if (m_spaceHeld) {
            startPan(event->position());
        } else if (m_picture.has_value()) {
            m_drawing = true;
            Q_EMIT penPressed(toPicture(event->position()), event->pressure());
        }
        break;
    case QEvent::TabletMove:
        if (m_panning) {
            const QPointF delta = event->position() - m_panFrom;
            m_panFrom = event->position();
            m_viewport.panBy({.x = delta.x(), .y = delta.y()});
            update();
        } else if (m_drawing) {
            Q_EMIT penMoved(toPicture(event->position()), event->pressure());
        }
        break;
    case QEvent::TabletRelease:
        if (m_panning) {
            m_panning = false;
        } else if (m_drawing) {
            m_drawing = false;
            Q_EMIT penReleased();
        }
        break;
    default:
        break;
    }
}

void CanvasView::wheelEvent(QWheelEvent *event)
{
    if ((event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)) != 0) {
        const double steps = event->angleDelta().y();
        m_viewport.zoomAt(m_viewport.zoom() * std::pow(wheelZoomBase, steps),
            {.x = event->position().x(), .y = event->position().y()});
        viewMoved();
        return;
    }
    const QPointF delta = event->pixelDelta().isNull() ? QPointF(event->angleDelta()) / 2
                                                       : QPointF(event->pixelDelta());
    m_viewport.panBy({.x = delta.x(), .y = delta.y()});
    update();
}

void CanvasView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spaceHeld = true;
        if (!m_panning) {
            setCursor(Qt::OpenHandCursor);
        }
        return;
    }
    QRhiWidget::keyPressEvent(event);
}

void CanvasView::keyReleaseEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spaceHeld = false;
        if (!m_panning) {
            setCursor(Qt::ArrowCursor);
        }
        return;
    }
    QRhiWidget::keyReleaseEvent(event);
}

bool CanvasView::event(QEvent *event)
{
    // o gesto de pinça do trackpad
    if (event->type() == QEvent::NativeGesture) {
        const auto *gesture = dynamic_cast<QNativeGestureEvent *>(event);
        if (gesture != nullptr && gesture->gestureType() == Qt::ZoomNativeGesture) {
            const QPointF at = mapFromGlobal(gesture->globalPosition());
            m_viewport.zoomAt(
                m_viewport.zoom() * (1 + gesture->value()), {.x = at.x(), .y = at.y()});
            viewMoved();
            return true;
        }
    }
    return QRhiWidget::event(event);
}

} // namespace click::ui
