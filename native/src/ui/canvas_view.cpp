#include "ui/canvas_view.h"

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
#include <QtConcurrent/QtConcurrentMap>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <rhi/qrhi.h>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace Qt::StringLiterals;

namespace click::ui {

namespace {

using domain::BlendMode;
using domain::toSize;

// por vértice de tile: posição (2), textura (2), opacidade e modo da camada (2)
constexpr int floatsPerVertex = 6;
constexpr int verticesPerQuad = 6;
// std140: a matriz (64 bytes), o tamanho do alvo, o lado do xadrez, arredondados a 16
constexpr quint32 uniformBytes = 80;
constexpr float checkerSide = 8;
// o Ctrl + roda do 1.x: cada passo da roda é um pouco de zoom
constexpr double wheelZoomBase = 1.002;
// 8 MB por quadro: mais que isso, copiar para a GPU e gerar as reduções passa do
// quadro; e abrir uma figura grande não junta cópias da figura inteira para enviar
constexpr std::size_t uploadsPerFrame = 32;

QShader shaderFrom(const QString &name)
{
    QFile file(u":/canvas/"_s + name + u".qsb"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QShader::fromSerialized(file.readAll());
}

// Os pixels de alfa reto de um tile, pré-multiplicados para o filtro de textura
// e para a mistura do hardware.
QImage premultiplied(const domain::Tile &tile)
{
    QImage image(tile.width(), tile.height(), QImage::Format_RGBA8888_Premultiplied);
    const auto bytes = tile.bytes();
    const std::size_t rowBytes = toSize(tile.width()) * domain::bytesPerPixel;
    for (int y = 0; y < tile.height(); ++y) {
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

void addQuad(std::vector<float> &vertices, const domain::Rect &area, float opacity, float mode)
{
    const auto l = static_cast<float>(area.left);
    const auto t = static_cast<float>(area.top);
    const auto r = static_cast<float>(area.right);
    const auto b = static_cast<float>(area.bottom);
    vertices.insert(vertices.end(),
        {l, t, 0, 0, opacity, mode, r, t, 1, 0, opacity, mode, l, b, 0, 1, opacity, mode, //
            l, b, 0, 1, opacity, mode, r, t, 1, 0, opacity, mode, r, b, 1, 1, opacity, mode});
}

} // namespace

// Tudo o que mora na GPU. Só este arquivo conhece a QRhi.
struct CanvasView::Gpu {
    // Um tile da figura, na GPU. Tiles nunca mudam: enquanto o mesmo objeto
    // estiver na figura, a textura dele serve, seja qual for a camada ou o lugar.
    struct Tile {
        // segura os pixels: enquanto a textura existir, o endereço é só deste tile
        domain::TiledImage::SharedTile source;
        std::unique_ptr<QRhiTexture> texture;
        std::unique_ptr<QRhiShaderResourceBindings> smooth;
        std::unique_ptr<QRhiShaderResourceBindings> sharp;
        // com o que já foi composto embaixo, lido de um dos dois alvos
        std::array<std::unique_ptr<QRhiShaderResourceBindings>, 4> over;
    };
    // onde o canto de um tile fica na figura
    struct Placed {
        int left = 0;
        int top = 0;
        Tile *tile = nullptr;
    };

    // Um dos dois alvos em que as camadas são compostas, do tamanho da tela:
    // fresh começa limpo, kept continua o que já estava nele.
    struct Target {
        std::unique_ptr<QRhiTexture> texture;
        std::unique_ptr<QRhiTextureRenderTarget> fresh;
        std::unique_ptr<QRhiTextureRenderTarget> kept;
        std::unique_ptr<QRhiShaderResourceBindings> reading;
    };

    QRhi *rhi = nullptr;
    std::unique_ptr<QRhiBuffer> uniforms;
    std::unique_ptr<QRhiBuffer> quads;
    std::unique_ptr<QRhiBuffer> screen;
    std::unique_ptr<QRhiBuffer> picture;
    std::unique_ptr<QRhiSampler> smoothSampler;
    std::unique_ptr<QRhiSampler> sharpSampler;
    std::unique_ptr<QRhiSampler> exactSampler;
    std::unique_ptr<QRhiRenderPassDescriptor> targetPass;
    std::unique_ptr<QRhiRenderPassDescriptor> keptPass;
    std::array<Target, 2> targets;
    QSize targetSize;
    std::unique_ptr<QRhiShaderResourceBindings> tileLayout;
    std::unique_ptr<QRhiShaderResourceBindings> overLayout;
    std::unique_ptr<QRhiShaderResourceBindings> readLayout;
    std::unique_ptr<QRhiGraphicsPipeline> normalPipeline;
    std::unique_ptr<QRhiGraphicsPipeline> overPipeline;
    std::unique_ptr<QRhiGraphicsPipeline> copyPipeline;
    std::unique_ptr<QRhiGraphicsPipeline> picturePipeline;
    std::unordered_map<const domain::Tile *, Tile> textures;
    std::optional<domain::Document> shown;
    std::unordered_map<int, std::vector<Placed>> layers;

    [[nodiscard]] QRhiShaderResourceBinding viewBinding() const
    {
        return QRhiShaderResourceBinding::uniformBuffer(0,
            QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage,
            uniforms.get());
    }

    [[nodiscard]] QRhiShaderResourceBindings *bindings(
        std::initializer_list<QRhiShaderResourceBinding> list) const
    {
        QRhiShaderResourceBindings *made = rhi->newShaderResourceBindings();
        made->setBindings(list);
        made->create();
        return made;
    }

    [[nodiscard]] static QRhiShaderResourceBinding textureAt(
        int binding, QRhiTexture *texture, QRhiSampler *sampler)
    {
        return QRhiShaderResourceBinding::sampledTexture(
            binding, QRhiShaderResourceBinding::FragmentStage, texture, sampler);
    }

    QRhiGraphicsPipeline *pipeline(const QString &vertex, const QString &fragment,
        const QRhiVertexInputLayout &input, QRhiShaderResourceBindings *layout,
        QRhiRenderPassDescriptor *pass, bool blends) const
    {
        QRhiGraphicsPipeline *made = rhi->newGraphicsPipeline();
        made->setShaderStages({{QRhiShaderStage::Vertex, shaderFrom(vertex)},
            {QRhiShaderStage::Fragment, shaderFrom(fragment)}});
        made->setVertexInputLayout(input);
        made->setShaderResourceBindings(layout);
        made->setRenderPassDescriptor(pass);
        if (blends) {
            // cores pré-multiplicadas: o modo normal é a mistura comum do hardware
            QRhiGraphicsPipeline::TargetBlend blend;
            blend.enable = true;
            blend.srcColor = QRhiGraphicsPipeline::One;
            blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
            blend.srcAlpha = QRhiGraphicsPipeline::One;
            blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
            made->setTargetBlends({blend});
        }
        made->create();
        return made;
    }

    void create(QRhiRenderPassDescriptor *screenPass, QRhiResourceUpdateBatch *updates)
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
        exactSampler.reset(rhi->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest,
            QRhiSampler::None, QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
        exactSampler->create();

        // dois triângulos que cobrem o alvo inteiro
        constexpr std::array<float, 12> wholeScreen {-1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1};
        screen.reset(
            rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(wholeScreen)));
        screen->create();
        updates->uploadStaticBuffer(screen.get(), wholeScreen.data());
        picture.reset(
            rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer, 12 * sizeof(float)));
        picture->create();

        // um alvo só para tirar a forma do passe; os de verdade vêm com o tamanho da tela
        std::unique_ptr<QRhiTexture> sample(
            rhi->newTexture(QRhiTexture::RGBA8, QSize(1, 1), 1, QRhiTexture::RenderTarget));
        sample->create();
        std::unique_ptr<QRhiTextureRenderTarget> sampleTarget(rhi->newTextureRenderTarget(
            QRhiTextureRenderTargetDescription(QRhiColorAttachment(sample.get()))));
        targetPass.reset(sampleTarget->newCompatibleRenderPassDescriptor());
        std::unique_ptr<QRhiTextureRenderTarget> sampleKept(rhi->newTextureRenderTarget(
            QRhiTextureRenderTargetDescription(QRhiColorAttachment(sample.get())),
            QRhiTextureRenderTarget::PreserveColorContents));
        keptPass.reset(sampleKept->newCompatibleRenderPassDescriptor());

        tileLayout.reset(bindings({viewBinding(), textureAt(1, nullptr, smoothSampler.get())}));
        overLayout.reset(bindings({viewBinding(), textureAt(1, nullptr, smoothSampler.get()),
            textureAt(2, nullptr, exactSampler.get())}));
        readLayout.reset(bindings({viewBinding(), textureAt(2, nullptr, exactSampler.get())}));

        QRhiVertexInputLayout tileInput;
        tileInput.setBindings({{floatsPerVertex * sizeof(float)}});
        tileInput.setAttributes({{0, 0, QRhiVertexInputAttribute::Float2, 0},
            {0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float)},
            {0, 2, QRhiVertexInputAttribute::Float2, 4 * sizeof(float)}});
        QRhiVertexInputLayout pointInput;
        pointInput.setBindings({{2 * sizeof(float)}});
        pointInput.setAttributes({{0, 0, QRhiVertexInputAttribute::Float2, 0}});

        normalPipeline.reset(pipeline(
            u"tile.vert"_s, u"tile.frag"_s, tileInput, tileLayout.get(), targetPass.get(), true));
        overPipeline.reset(pipeline(
            u"tile.vert"_s, u"blend.frag"_s, tileInput, overLayout.get(), targetPass.get(), false));
        copyPipeline.reset(pipeline(u"screen.vert"_s, u"copy.frag"_s, pointInput, readLayout.get(),
            targetPass.get(), false));
        picturePipeline.reset(pipeline(
            u"picture.vert"_s, u"picture.frag"_s, pointInput, readLayout.get(), screenPass, false));
    }

    // Os dois alvos acompanham o tamanho da tela; o que lia deles é refeito.
    void fitTargets(QSize size)
    {
        if (size == targetSize) {
            return;
        }
        targetSize = size;
        for (Target &target : targets) {
            target.texture.reset(
                rhi->newTexture(QRhiTexture::RGBA8, size, 1, QRhiTexture::RenderTarget));
            target.texture->create();
            target.fresh.reset(rhi->newTextureRenderTarget(
                QRhiTextureRenderTargetDescription(QRhiColorAttachment(target.texture.get()))));
            target.fresh->setRenderPassDescriptor(targetPass.get());
            target.fresh->create();
            target.kept.reset(rhi->newTextureRenderTarget(
                QRhiTextureRenderTargetDescription(QRhiColorAttachment(target.texture.get())),
                QRhiTextureRenderTarget::PreserveColorContents));
            target.kept->setRenderPassDescriptor(keptPass.get());
            target.kept->create();
            target.reading.reset(
                bindings({viewBinding(), textureAt(2, target.texture.get(), exactSampler.get())}));
        }
        for (auto &[source, tile] : textures) {
            for (auto &over : tile.over) {
                over.reset();
            }
        }
    }

    // Reserva texturas só para o lote que vai neste quadro. Se a figura mudar
    // entre quadros, não sobra um envio para uma textura que já foi descartada.
    bool queueUploads(const domain::Document &next, std::vector<Tile *> &missing)
    {
        for (const domain::Layer &layer : next.layers()) {
            for (const auto &placed : layer.pixels.placedTiles()) {
                if (textures.contains(placed.tile.get())) {
                    continue;
                }
                if (missing.size() == uploadsPerFrame) {
                    return true;
                }
                Tile &tile = textures[placed.tile.get()];
                tile.source = placed.tile;
                missing.push_back(&tile);
            }
        }
        return false;
    }

    // Passa a mostrar next. Devolve se ainda falta enviar algum tile.
    bool sync(const domain::Document &next, QRhiResourceUpdateBatch *updates)
    {
        std::vector<Tile *> missing;
        const bool more = queueUploads(next, missing);
        const auto images = QtConcurrent::blockingMapped<QList<QImage>>(
            missing, [](const Tile *tile) { return premultiplied(*tile->source); });
        for (std::size_t index = 0; index < missing.size(); ++index) {
            upload(*missing[index], images.at(static_cast<qsizetype>(index)), updates);
        }
        place(next, more);
        return more;
    }

    // Onde cada tile de next aparece; um que ainda não está na GPU mostra o
    // tile que estava no mesmo lugar da mesma camada. Solta o resto.
    void place(const domain::Document &next, bool partly)
    {
        std::map<std::tuple<int, int, int>, Tile *> before;
        if (partly) {
            for (const auto &[id, placed] : layers) {
                for (const Placed &tile : placed) {
                    before.emplace(std::tuple {id, tile.left, tile.top}, tile.tile);
                }
            }
        }
        std::unordered_map<int, std::vector<Placed>> after;
        std::unordered_set<const domain::Tile *> used;
        for (const domain::Layer &layer : next.layers()) {
            std::vector<Placed> &placed = after[layer.id];
            for (const auto &tile : layer.pixels.placedTiles()) {
                const int left = layer.offsetX + tile.left;
                const int top = layer.offsetY + tile.top;
                Tile *shows = nullptr;
                if (const auto ready = textures.find(tile.tile.get()); ready != textures.end()) {
                    shows = &ready->second;
                } else {
                    const auto found = before.find({layer.id, left, top});
                    if (found == before.end()) {
                        continue;
                    }
                    shows = found->second;
                }
                used.insert(shows->source.get());
                placed.push_back({.left = left, .top = top, .tile = shows});
            }
        }
        layers = std::move(after);
        shown = next;
        std::erase_if(textures, [&used](const auto &entry) { return !used.contains(entry.first); });
    }

    void upload(Tile &tile, const QImage &pixels, QRhiResourceUpdateBatch *updates) const
    {
        tile.texture.reset(rhi->newTexture(QRhiTexture::RGBA8, pixels.size(), 1,
            QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips));
        tile.texture->create();
        tile.smooth.reset(
            bindings({viewBinding(), textureAt(1, tile.texture.get(), smoothSampler.get())}));
        tile.sharp.reset(
            bindings({viewBinding(), textureAt(1, tile.texture.get(), sharpSampler.get())}));
        updates->uploadTexture(tile.texture.get(), pixels);
        updates->generateMips(tile.texture.get());
    }

    // Os tiles que aparecem, camada a camada, a de baixo primeiro. Camadas
    // normais seguidas ficam no mesmo grupo; cada camada de outro modo é um grupo.
    struct Draw {
        QRhiShaderResourceBindings *bindings = nullptr;
        Tile *tile = nullptr;
        quint32 first = 0;
    };
    struct Run {
        bool over = false;
        std::vector<Draw> draws;
    };

    std::vector<Run> collect(const domain::Rect &visible, bool sharp, std::vector<float> &vertices)
    {
        std::vector<Run> runs(1);
        if (!shown.has_value()) {
            return runs;
        }
        const auto side = static_cast<double>(domain::tileSize);
        for (const domain::Layer &layer : shown->layers()) {
            if (!layer.visible || layer.opacity <= 0) {
                continue;
            }
            const bool normal = layer.blend == BlendMode::Normal;
            if (!normal) {
                runs.push_back({.over = true, .draws = {}});
            }
            for (const Placed &placed : layers[layer.id]) {
                const domain::Rect area {.left = static_cast<double>(placed.left),
                    .top = static_cast<double>(placed.top),
                    .right = placed.left + side,
                    .bottom = placed.top + side};
                if (area.right <= visible.left || area.left >= visible.right
                    || area.bottom <= visible.top || area.top >= visible.bottom) {
                    continue;
                }
                const auto first = static_cast<quint32>(vertices.size() / floatsPerVertex);
                addQuad(vertices, area, static_cast<float>(layer.opacity),
                    static_cast<float>(std::to_underlying(layer.blend)));
                Tile &tile = *placed.tile;
                QRhiShaderResourceBindings *bindings = sharp ? tile.sharp.get() : tile.smooth.get();
                runs.back().draws.push_back({.bindings = bindings, .tile = &tile, .first = first});
            }
            if (!normal) {
                // as camadas normais de cima continuam no mesmo alvo
                runs.push_back({});
            }
        }
        return runs;
    }

    void uploadQuads(
        const std::vector<float> &vertices, QSizeF size, QRhiResourceUpdateBatch *updates)
    {
        const auto bytes =
            static_cast<quint32>(std::max<std::size_t>(vertices.size(), 1) * sizeof(float));
        if (quads == nullptr || quads->size() < bytes) {
            quads.reset(rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer, bytes * 2));
            quads->create();
        }
        if (!vertices.empty()) {
            updates->updateDynamicBuffer(quads.get(), 0,
                static_cast<quint32>(vertices.size() * sizeof(float)), vertices.data());
        }
        const auto right = static_cast<float>(size.width());
        const auto bottom = static_cast<float>(size.height());
        const std::array<float, 12> corners {
            0, 0, right, 0, 0, bottom, 0, bottom, right, 0, right, bottom};
        updates->updateDynamicBuffer(picture.get(), 0, sizeof(corners), corners.data());
    }

    // Compõe os grupos nos dois alvos; devolve o alvo em que a figura ficou.
    // Um modo que não é o normal lê o que está embaixo de um alvo e escreve no
    // outro; as camadas normais continuam no alvo em que estão, num passe que
    // guarda o que havia. Copiar e depois misturar no mesmo passe perdia os
    // desenhos misturados no Metal.
    int compose(QRhiCommandBuffer *commands, std::vector<Run> &runs, bool sharp,
        const QRhiViewport &viewport, QRhiResourceUpdateBatch *&updates)
    {
        const QRhiCommandBuffer::VertexInput quadInput(quads.get(), 0);
        const QRhiCommandBuffer::VertexInput screenInput(screen.get(), 0);
        int current = 0;
        bool first = true;
        for (Run &run : runs) {
            if (run.draws.empty() && !first && !run.over) {
                continue;
            }
            const int reading = current;
            if (run.over) {
                current = 1 - current;
            }
            Target &target = targets.at(toSize(current));
            QRhiTextureRenderTarget *into =
                first || run.over ? target.fresh.get() : target.kept.get();
            commands->beginPass(into, Qt::transparent, {1.0F, 0}, std::exchange(updates, nullptr));
            first = false;
            commands->setViewport(viewport);
            if (run.over) {
                commands->setGraphicsPipeline(copyPipeline.get());
                commands->setShaderResources(targets.at(toSize(reading)).reading.get());
                commands->setVertexInput(0, 1, &screenInput);
                commands->draw(verticesPerQuad);
            }
            if (!run.draws.empty()) {
                commands->setGraphicsPipeline(run.over ? overPipeline.get() : normalPipeline.get());
                commands->setVertexInput(0, 1, &quadInput);
                for (const Draw &draw : run.draws) {
                    commands->setShaderResources(
                        run.over ? overBindings(*draw.tile, reading, sharp) : draw.bindings);
                    commands->draw(verticesPerQuad, 1, draw.first);
                }
            }
            commands->endPass();
        }
        return current;
    }

    // A figura composta sobre o xadrez, cercada de cinza.
    void present(QRhiCommandBuffer *commands, QRhiRenderTarget *screenTarget, int composed,
        const QRhiViewport &viewport, bool shows, const QColor &surround)
    {
        commands->beginPass(screenTarget, surround, {1.0F, 0});
        if (shows) {
            const QRhiCommandBuffer::VertexInput pictureInput(picture.get(), 0);
            commands->setGraphicsPipeline(picturePipeline.get());
            commands->setViewport(viewport);
            commands->setShaderResources(targets.at(toSize(composed)).reading.get());
            commands->setVertexInput(0, 1, &pictureInput);
            commands->draw(verticesPerQuad);
        }
        commands->endPass();
    }

    QRhiShaderResourceBindings *overBindings(Tile &tile, int reading, bool sharp)
    {
        auto &slot = tile.over.at(toSize(reading * 2 + (sharp ? 1 : 0)));
        if (slot == nullptr) {
            slot.reset(bindings({viewBinding(),
                textureAt(1, tile.texture.get(), sharp ? sharpSampler.get() : smoothSampler.get()),
                textureAt(2, targets.at(toSize(reading)).texture.get(), exactSampler.get())}));
        }
        return slot.get();
    }
};

CanvasView::CanvasView(QWidget *parent)
    : QRhiWidget(parent)
    , m_gpu(std::make_unique<Gpu>())
{
    setObjectName(u"canvas"_s);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(false);
}

CanvasView::~CanvasView() = default;

void CanvasView::showPicture(const domain::Document &picture)
{
    // Outra aba pode usar os mesmos ids de camada. Seus tiles pendentes
    // nunca devem mostrar os pixels da figura anterior.
    m_gpu->layers.clear();
    m_picture = picture;
    m_viewport.setPicture(picture.width(), picture.height());
    m_changed = true;
    Q_EMIT zoomChanged(m_viewport.zoom());
    update();
}

void CanvasView::restoreViewport(const Viewport &viewport)
{
    m_viewport = viewport;
    // a janela pode ter mudado de tamanho desde então
    m_viewport.setView(width(), height());
    Q_EMIT zoomChanged(m_viewport.zoom());
    update();
}

void CanvasView::updatePicture(const domain::Document &picture)
{
    if (!m_picture.has_value() || picture.width() != m_picture->width()
        || picture.height() != m_picture->height()) {
        showPicture(picture);
        return;
    }
    m_picture = picture;
    m_changed = true;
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
    Q_EMIT viewChanged();
    update();
}

void CanvasView::setNavigation(Navigation navigation)
{
    m_navigation = navigation;
}

void CanvasView::setRestingCursor(const QCursor &cursor)
{
    m_restingCursor = cursor;
    if (!m_panning && !m_spaceHeld) {
        setCursor(cursor);
    }
}

void CanvasView::showRestingCursor()
{
    setCursor(m_spaceHeld ? QCursor(Qt::OpenHandCursor) : m_restingCursor);
}

void CanvasView::panTo(QPointF at)
{
    const QPointF delta = at - m_panFrom;
    m_panFrom = at;
    m_viewport.panBy({.x = delta.x(), .y = delta.y()});
    Q_EMIT viewChanged();
    update();
}

void CanvasView::zoomClick(QPointF at, Qt::KeyboardModifiers keys)
{
    const int direction = keys.testFlag(Qt::AltModifier) ? -1 : 1;
    if (const auto next = Viewport::nextZoom(m_viewport.zoom(), direction); next.has_value()) {
        m_viewport.zoomAt(*next, {.x = at.x(), .y = at.y()});
        viewMoved();
    }
}

QPointF CanvasView::toPicture(QPointF viewPoint) const
{
    const domain::Point at = m_viewport.toPicture({.x = viewPoint.x(), .y = viewPoint.y()});
    return {at.x, at.y};
}

void CanvasView::initialize(QRhiCommandBuffer *commands)
{
    if (m_gpu->rhi != rhi()) {
        m_gpu = std::make_unique<Gpu>();
        m_gpu->rhi = rhi();
        QRhiResourceUpdateBatch *updates = rhi()->nextResourceUpdateBatch();
        m_gpu->create(renderTarget()->renderPassDescriptor(), updates);
        commands->resourceUpdate(updates);
        m_changed = m_picture.has_value();
    }
    m_gpu->fitTargets(renderTarget()->pixelSize());
}

void CanvasView::render(QRhiCommandBuffer *commands)
{
    Gpu &gpu = *m_gpu;
    QRhiResourceUpdateBatch *updates = gpu.rhi->nextResourceUpdateBatch();
    if (m_changed && m_picture.has_value()) {
        m_changed = gpu.sync(*m_picture, updates);
        if (m_changed) {
            update();
        }
    }
    const QSize pixels = renderTarget()->pixelSize();
    const double ratio = pixels.width() / std::max(1.0, static_cast<double>(width()));
    updates->updateDynamicBuffer(
        gpu.uniforms.get(), 0, uniformBytes, viewUniform(pixels, ratio).data());

    // de perto os pixels aparecem como quadrados; de longe, misturados
    const bool sharp = m_viewport.zoom() * ratio >= 1;
    std::vector<float> vertices;
    std::vector<Gpu::Run> runs = gpu.collect(m_viewport.visiblePicture(), sharp, vertices);
    QSizeF size;
    if (gpu.shown.has_value()) {
        size = QSizeF(gpu.shown->width(), gpu.shown->height());
    }
    gpu.uploadQuads(vertices, size, updates);
    const QRhiViewport viewport(
        0, 0, static_cast<float>(pixels.width()), static_cast<float>(pixels.height()));
    const int composed = gpu.compose(commands, runs, sharp, viewport, updates);
    gpu.present(commands, renderTarget(), composed, viewport, gpu.shown.has_value(),
        palette().color(QPalette::Window));
    Q_EMIT frameShown();
}

std::array<float, uniformBytes / sizeof(float)> CanvasView::viewUniform(
    QSize pixels, double ratio) const
{
    QMatrix4x4 transform = m_gpu->rhi->clipSpaceCorrMatrix();
    transform.ortho(0, static_cast<float>(width()), static_cast<float>(height()), 0, -1, 1);
    const domain::Point origin = m_viewport.origin();
    transform.translate(static_cast<float>(origin.x), static_cast<float>(origin.y));
    transform.scale(static_cast<float>(m_viewport.zoom()));
    std::array<float, uniformBytes / sizeof(float)> uniform {};
    std::memcpy(uniform.data(), transform.constData(), 16 * sizeof(float));
    uniform[16] = static_cast<float>(pixels.width());
    uniform[17] = static_cast<float>(pixels.height());
    uniform[18] = checkerSide * static_cast<float>(ratio);
    return uniform;
}

void CanvasView::releaseResources()
{
    m_gpu = std::make_unique<Gpu>();
}

void CanvasView::resizeEvent(QResizeEvent *event)
{
    const double before = m_viewport.zoom();
    m_viewport.setView(width(), height());
    if (before != m_viewport.zoom()) {
        viewMoved();
    }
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
    const bool left = event->button() == Qt::LeftButton;
    if (event->button() == Qt::MiddleButton
        || (left && (m_spaceHeld || m_navigation == Navigation::Hand))) {
        startPan(event->position());
        return;
    }
    if (left && m_navigation == Navigation::Zoom) {
        zoomClick(event->position(), event->modifiers());
        return;
    }
    if (left && m_picture.has_value()) {
        m_drawing = true;
        Q_EMIT penPressed(toPicture(event->position()), 1);
    }
}

void CanvasView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        panTo(event->position());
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
        showRestingCursor();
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
        if (m_spaceHeld || m_navigation == Navigation::Hand) {
            startPan(event->position());
        } else if (m_navigation == Navigation::Zoom) {
            zoomClick(event->position(), event->modifiers());
        } else if (m_picture.has_value()) {
            m_drawing = true;
            Q_EMIT penPressed(toPicture(event->position()), event->pressure());
        }
        break;
    case QEvent::TabletMove:
        if (m_panning) {
            panTo(event->position());
        } else if (m_drawing) {
            Q_EMIT penMoved(toPicture(event->position()), event->pressure());
        }
        break;
    case QEvent::TabletRelease:
        if (m_panning) {
            m_panning = false;
            showRestingCursor();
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
    Q_EMIT viewChanged();
    update();
}

void CanvasView::keyPressEvent(QKeyEvent *event)
{
    const int step = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
    switch (event->key()) {
    case Qt::Key_Left:
        Q_EMIT nudgeRequested(-step, 0);
        return;
    case Qt::Key_Right:
        Q_EMIT nudgeRequested(step, 0);
        return;
    case Qt::Key_Up:
        Q_EMIT nudgeRequested(0, -step);
        return;
    case Qt::Key_Down:
        Q_EMIT nudgeRequested(0, step);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        Q_EMIT confirmRequested();
        return;
    case Qt::Key_Escape:
        Q_EMIT cancelRequested();
        return;
    default:
        break;
    }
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
            showRestingCursor();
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
