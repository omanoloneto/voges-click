// Mede a janela de verdade com a figura grande: a mesma figura e os mesmos
// passos de benchmark/large_picture.dart do 1.x que o canvas já sabe fazer,
// um movimento do ponteiro por quadro. Deixe a janela na frente enquanto roda.
//
//   bench_canvas [fit|actual|view|check|switch ...]
#include "application/image_clipboard.h"
#include "application/interface_language.h"
#include "application/language_choice.h"
#include "application/language_store.h"
#include "application/text_layer.h"
#include "application/tool_settings.h"
#include "domain/compositor.h"
#include "infrastructure/thread_pool_workers.h"
#include "large_picture_builder.h"
#include "ui/canvas_view.h"
#include "ui/interface_translator.h"
#include "ui/main_window.h"
#include "ui/picture_editor.h"
#include "ui/prompts.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QImage>
#include <QMouseEvent>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <format>
#include <functional>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#ifdef __APPLE__
#include <libproc.h>
#include <unistd.h>
#endif

using namespace click;

namespace {

// Nada guardado: o idioma é o do sistema, e nada é salvo.
class NoLanguageStore final : public application::LanguageStore {
public:
    [[nodiscard]] std::optional<application::InterfaceLanguage> chosenLanguage() const override
    {
        return application::InterfaceLanguage::English;
    }
    void setChosenLanguage(std::optional<application::InterfaceLanguage> language) override
    {
        static_cast<void>(language);
    }
};

// O benchmark não abre arquivos.
class NoPictureReader final : public application::PictureReader {
public:
    [[nodiscard]] std::expected<application::ReadPicture, application::ReadFailure> readFile(
        const std::filesystem::path &path) const override
    {
        static_cast<void>(path);
        return std::unexpected(application::ReadFailure::CouldNotRead);
    }
};

// O benchmark não grava nem pergunta nada: ao fechar, a figura pintada vai embora.
class NoPictureWriter final : public application::PictureWriter {
public:
    [[nodiscard]] std::expected<std::vector<std::uint8_t>, application::WriteFailure> write(
        const domain::Document &document, application::SaveFormat format) const override
    {
        static_cast<void>(document);
        static_cast<void>(format);
        return std::unexpected(application::WriteFailure::CouldNotEncode);
    }

    [[nodiscard]] std::expected<void, application::WriteFailure> writeFile(
        const domain::Document &document, application::SaveFormat format,
        const std::filesystem::path &path) const override
    {
        static_cast<void>(document);
        static_cast<void>(format);
        static_cast<void>(path);
        return std::unexpected(application::WriteFailure::CouldNotWrite);
    }
};

class NoText final : public application::TextRenderer {
public:
    [[nodiscard]] std::optional<domain::RgbaImage> render(
        std::string_view text, const application::TextStyle &style) const override
    {
        static_cast<void>(text);
        static_cast<void>(style);
        return std::nullopt;
    }
};

class NoClipboard final : public application::ImageClipboard {
public:
    void write(const domain::RgbaImage &pixels, std::uint64_t mark) override
    {
        static_cast<void>(pixels);
        static_cast<void>(mark);
    }

    [[nodiscard]] std::expected<application::ClipboardImage, application::PasteFailure>
    read() const override
    {
        return std::unexpected(application::PasteFailure::Empty);
    }
};

class NoPrompts final : public ui::Prompts {
public:
    [[nodiscard]] ui::UnsavedChoice askToSave(QWidget *parent, const QString &name) override
    {
        static_cast<void>(parent);
        static_cast<void>(name);
        return ui::UnsavedChoice::Discard;
    }

    [[nodiscard]] QStringList chooseOpenFiles(
        QWidget * /*parent*/, const QString & /*title*/, const QString & /*filter*/) override
    {
        return {};
    }

    [[nodiscard]] std::optional<ui::ChosenFile> chooseSaveFile(
        QWidget *parent, const QString &suggestedName, application::SaveFormat format) override
    {
        static_cast<void>(parent);
        static_cast<void>(suggestedName);
        static_cast<void>(format);
        return std::nullopt;
    }

    void warn(QWidget *parent, const QString &title, const QString &message) override
    {
        static_cast<void>(parent);
        static_cast<void>(title);
        static_cast<void>(message);
    }

    [[nodiscard]] std::optional<domain::Rgba> askColor(
        QWidget *parent, domain::Rgba initial) override
    {
        static_cast<void>(parent);
        static_cast<void>(initial);
        return std::nullopt;
    }

    [[nodiscard]] std::optional<QSize> askPictureSize(QWidget *parent, QSize initial) override
    {
        static_cast<void>(parent);
        static_cast<void>(initial);
        return std::nullopt;
    }

    [[nodiscard]] std::optional<ui::ResizeRequest> askResize(
        QWidget *parent, QSize current) override
    {
        static_cast<void>(parent);
        static_cast<void>(current);
        return std::nullopt;
    }

    [[nodiscard]] std::optional<ui::TextRequest> askText(QWidget *parent) override
    {
        static_cast<void>(parent);
        return std::nullopt;
    }

    [[nodiscard]] std::optional<QString> askLayerName(
        QWidget *parent, const QString &current) override
    {
        static_cast<void>(parent);
        static_cast<void>(current);
        return std::nullopt;
    }
};

// A memória do processo, em MB. No macOS, o phys_footprint, que conta também
// a memória da placa de vídeo, como as medidas do 1.x; nos outros, zero.
long footprintMegabytes()
{
#ifdef __APPLE__
    rusage_info_v4 usage {};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): a interface do sistema
    if (proc_pid_rusage(getpid(), RUSAGE_INFO_V4, reinterpret_cast<rusage_info_t *>(&usage)) == 0) {
        return static_cast<long>(usage.ri_phys_footprint >> 20U);
    }
#endif
    return 0;
}

class Bench {
public:
    explicit Bench(ui::MainWindow &window)
        : m_canvas(window.canvas())
        , m_editor(window.editor())
    {
        QObject::connect(&m_canvas, &ui::CanvasView::frameShown, &m_canvas,
            [this] { m_frames.push_back(m_clock.nsecsElapsed()); });
        m_clock.start();
    }

    // Espera o quadro seguinte ir para a tela.
    void frame(int count = 1)
    {
        for (int i = 0; i < count; ++i) {
            const std::size_t seen = m_frames.size();
            m_canvas.update();
            QEventLoop loop;
            QTimer timeout;
            timeout.setSingleShot(true);
            QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
            QObject::connect(&m_canvas, &ui::CanvasView::frameShown, &loop, &QEventLoop::quit);
            timeout.start(2000);
            while (m_frames.size() == seen && timeout.isActive()) {
                loop.exec();
            }
        }
    }

    // Espera a tela mostrar a figura de agora.
    void settle()
    {
        while (!m_canvas.isUpToDate()) {
            frame();
        }
    }

    void step(const std::string &name, const std::function<void()> &run)
    {
        frame(2);
        const std::size_t first = m_frames.size();
        const qint64 start = m_clock.nsecsElapsed();
        run();
        const double took = static_cast<double>(m_clock.nsecsElapsed() - start) / 1e6;
        std::vector<double> gaps;
        for (std::size_t at = first + 1; at < m_frames.size(); ++at) {
            gaps.push_back(static_cast<double>(m_frames[at] - m_frames[at - 1]) / 1e6);
        }
        std::string line = std::format("{:<48} {:7.0f} ms", name, took);
        if (!gaps.empty()) {
            std::vector<double> sorted = gaps;
            std::ranges::sort(sorted);
            double total = 0;
            for (const double gap : gaps) {
                total += gap;
            }
            line += std::format(" | {:3} frames {:6.1f} each | 90 % {:6.1f} worst {:6.1f}",
                gaps.size(), total / static_cast<double>(gaps.size()),
                sorted[(sorted.size() - 1) * 9 / 10], sorted.back());
        }
        line += std::format(" | footprint {} MB", footprintMegabytes());
        std::puts(line.c_str());
        static_cast<void>(std::fflush(stdout));
    }

    // Um traço ondulado de moves movimentos, um por quadro, com o botão ainda apertado.
    void stroke(QPointF center, double span, int moves)
    {
        const auto at = [center, span, moves](int i) {
            const double along = static_cast<double>(i) / moves;
            return center
                + QPointF(span * (along - 0.5), span / 6 * std::sin(along * std::numbers::pi * 4));
        };
        send(QEvent::MouseButtonPress, at(0), Qt::LeftButton);
        frame();
        for (int i = 1; i <= moves; ++i) {
            send(QEvent::MouseMove, at(i), Qt::LeftButton);
            frame();
        }
    }

    void release(QPointF at) { send(QEvent::MouseButtonRelease, at, Qt::NoButton); }

    // O ponto da tela onde fica um ponto da figura.
    [[nodiscard]] QPointF onScreen(QPointF picture) const
    {
        const double zoom = m_canvas.zoom();
        const QPointF middle(m_canvas.width() / 2.0, m_canvas.height() / 2.0);
        return middle + (picture - m_center) * zoom;
    }

    [[nodiscard]] QPointF pictureToScreen(QPointF picture) const { return onScreen(picture); }
    [[nodiscard]] QPointF screenToPicture(QPointF screen) const
    {
        const QPointF middle(m_canvas.width() / 2.0, m_canvas.height() / 2.0);
        return m_center + (screen - middle) / m_canvas.zoom();
    }

    void centerOn(QPointF picture)
    {
        m_center = picture;
        m_canvas.centerOn(picture);
    }

    ui::CanvasView &canvas() { return m_canvas; }
    ui::PictureEditor &editor() { return m_editor; }

private:
    void send(QEvent::Type type, QPointF picturePoint, Qt::MouseButton button)
    {
        const QPointF local = onScreen(picturePoint);
        const Qt::MouseButtons held =
            type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton;
        QMouseEvent event(type, local, m_canvas.mapToGlobal(local),
            button == Qt::NoButton ? Qt::LeftButton : button, held, {});
        QCoreApplication::sendEvent(&m_canvas, &event);
    }

    ui::CanvasView &m_canvas;
    ui::PictureEditor &m_editor;
    QElapsedTimer m_clock;
    std::vector<qint64> m_frames;
    QPointF m_center;
};

void strokes(Bench &bench, const std::string &at, double span, int background, int large, int small)
{
    const QPointF middle(benchmarks::largePictureSide / 2.0, benchmarks::largePictureSide / 2.0);
    struct Kind {
        std::string name;
        int layer;
        application::Tool tool;
        double size;
        double hardness;
    };
    const std::vector<Kind> kinds {
        {.name = "brush 40 px soft, small layer",
            .layer = small,
            .tool = application::Tool::Brush,
            .size = 40,
            .hardness = 0},
        {.name = "brush 400 px soft, large layer",
            .layer = large,
            .tool = application::Tool::Brush,
            .size = 400,
            .hardness = 0},
        {.name = "pencil 12 px, background",
            .layer = background,
            .tool = application::Tool::Pencil,
            .size = 12,
            .hardness = 1},
        {.name = "eraser 80 px hard, background",
            .layer = background,
            .tool = application::Tool::Eraser,
            .size = 80,
            .hardness = 1},
    };
    for (const Kind &kind : kinds) {
        bench.editor().setActiveLayer(kind.layer);
        bench.editor().changeTools([&kind](application::ToolSettings &tools) {
            tools.setTool(kind.tool);
            tools.setSize(kind.size);
            tools.setHardness(kind.hardness);
        });
        bench.step(at + " " + kind.name + ": stroke", [&] { bench.stroke(middle, span, 60); });
        bench.step(at + " " + kind.name + ": commit", [&] {
            bench.release(middle);
            bench.frame(3);
        });
    }
    bench.step(at + " undo x4", [&] {
        for (int i = 0; i < 4; ++i) {
            bench.editor().undo();
            bench.frame(2);
        }
    });
    bench.step(at + " redo x4", [&] {
        for (int i = 0; i < 4; ++i) {
            bench.editor().redo();
            bench.frame(2);
        }
    });
    bench.editor().setActiveLayer(large);
    bench.step(at + " layer opacity slider, 30 frames", [&] {
        for (int i = 0; i < 30; ++i) {
            bench.editor().setActiveLayerOpacity(0.4 + i / 60.0);
            bench.frame();
        }
    });
}

void zoom(Bench &bench, double from, double to, int frames)
{
    for (int i = 1; i <= frames; ++i) {
        bench.canvas().setZoom(from * std::pow(to / from, static_cast<double>(i) / frames));
        bench.frame();
    }
}

// Em 100 %, o que a tela mostra tem de ser a figura que o compositor do domínio
// faz, sobre o xadrez: a GPU compõe com as mesmas contas.
void check(Bench &bench, const domain::Document &picture, QPointF center)
{
    bench.canvas().setZoom(1);
    // a figura alinhada aos pixels da tela: o meio da vista pode cair entre dois
    const QPointF middle(bench.canvas().width() / 2.0, bench.canvas().height() / 2.0);
    bench.centerOn(QPointF(std::floor(center.x()) + middle.x() - std::floor(middle.x()),
        std::floor(center.y()) + middle.y() - std::floor(middle.y())));
    bench.settle();
    bench.frame(3);
    const QImage shown = bench.canvas().grabFramebuffer().convertToFormat(QImage::Format_RGBA8888);
    const double ratio = shown.width() / static_cast<double>(bench.canvas().width());
    const QPointF corner = bench.screenToPicture(QPointF(0, 0));
    const int left = static_cast<int>(std::ceil(corner.x()));
    const int top = static_cast<int>(std::ceil(corner.y()));
    const int width = bench.canvas().width() - 2;
    const int height = bench.canvas().height() - 2;
    const domain::RgbaImage expected = domain::composite(
        picture, {.left = left, .top = top, .right = left + width, .bottom = top + height});
    int worst = 0;
    long beyond = 0;
    const long total = static_cast<long>(width) * height * 3;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const QPointF onScreen =
                bench.pictureToScreen(QPointF(left + x + 0.5, top + y + 0.5)) * ratio;
            const QRgb got =
                shown.pixel(static_cast<int>(onScreen.x()), static_cast<int>(onScreen.y()));
            const domain::Rgba want = expected.pixel(x, y);
            // o xadrez de 8 px da tela, como no shader
            const int cell = (static_cast<int>(std::floor(onScreen.x() / (8 * ratio)))
                                 + static_cast<int>(std::floor(onScreen.y() / (8 * ratio))))
                % 2;
            const double shade = cell == 0 ? 255 : 0.82 * 255;
            const auto over = [&want, shade](int channel) {
                return channel * want.a / 255.0 + shade * (1 - want.a / 255.0);
            };
            const std::array<double, 3> wanted {over(want.r), over(want.g), over(want.b)};
            const std::array<int, 3> gotten {qRed(got), qGreen(got), qBlue(got)};
            for (std::size_t c = 0; c < 3; ++c) {
                const int gap =
                    static_cast<int>(std::lround(std::abs(gotten.at(c) - wanted.at(c))));
                worst = std::max(worst, gap);
                beyond += gap > 2 ? 1 : 0;
            }
        }
    }
    std::puts(
        std::format("check at 100%: {}x{} px, worst {} steps, {} of {} channels off by more than 2",
            width, height, worst, beyond, total)
            .c_str());
}

// Interrompe o envio de uma figura grande com outra de uma só textura.
// A GPU precisa mostrar a segunda no primeiro quadro, sem uploads da anterior.
bool switchDuringUpload(Bench &bench, const domain::Document &picture)
{
    ui::CanvasView &canvas = bench.canvas();
    canvas.showPicture(picture);
    bench.frame();
    if (canvas.isUpToDate()) {
        return false;
    }
    constexpr domain::Rgba red {.r = 255, .a = 255};
    canvas.showPicture({256, 256,
        {{.id = 1, .name = "Red", .pixels = domain::TiledImage::filled(256, 256, red)}}});
    bench.frame();
    if (!canvas.isUpToDate()) {
        return false;
    }
    const QImage shown = canvas.grabFramebuffer();
    return !shown.isNull() && shown.pixelColor(shown.rect().center()) == QColor(Qt::red);
}

int run(int argc, char **argv)
{
    const QApplication app(argc, argv);
    std::vector<std::string> groups;
    for (int i = 1; i < argc; ++i) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): argv
        groups.emplace_back(argv[i]);
    }
    if (groups.empty()) {
        groups = {"fit", "actual", "view"};
    }
    const auto wants = [&groups](const std::string &group) {
        return std::ranges::find(groups, group) != groups.end();
    };

    NoLanguageStore store;
    application::LanguageChoice languages(store, {"en"});
    ui::InterfaceTranslator translator;
    const NoPictureReader reader;
    const NoPictureWriter writer;
    const NoText text;
    NoClipboard clipboard;
    infrastructure::ThreadPoolWorkers workers;
    NoPrompts prompts;
    ui::MainWindow window({.languages = languages,
        .translator = translator,
        .reader = reader,
        .writer = writer,
        .text = text,
        .clipboard = clipboard,
        .workers = workers,
        .prompts = prompts});
    window.resize(1280, 860);
    window.show();
    window.raise();
    window.activateWindow();

    Bench bench(window);
    bench.frame(5);
    const domain::Document picture = benchmarks::largePicture();
    const int background = picture.layers()[0].id;
    const int large = picture.layers()[2].id;
    const int small = picture.layers().back().id;
    const QPointF middle(benchmarks::largePictureSide / 2.0, benchmarks::largePictureSide / 2.0);
    std::puts(std::format("window {}x{} at {}x, {} layers, groups {}", window.width(),
        window.height(), window.devicePixelRatio(), picture.layers().size(), groups.size())
            .c_str());
    if (wants("switch")) {
        if (!switchDuringUpload(bench, picture)) {
            static_cast<void>(std::fputs("switch during upload failed\n", stderr));
            return 1;
        }
        std::puts("switch during upload: ready in one frame");
    }
    bench.step("open the picture", [&] {
        window.openPicture(picture);
        bench.settle();
    });
    bench.centerOn(middle);
    const double fit = bench.canvas().zoom();

    if (wants("fit")) {
        strokes(bench, "fit", 5000, background, large, small);
    }
    if (wants("actual")) {
        bench.step("zoom fit to 100% in 12 frames", [&] { zoom(bench, fit, 1, 12); });
        bench.centerOn(middle);
        strokes(bench, "100%", 600, background, large, small);
    }
    if (wants("view")) {
        bench.canvas().setZoom(1);
        bench.centerOn(middle);
        bench.step("pan at 100%, 60 frames", [&] {
            for (int i = 0; i <= 60; ++i) {
                bench.centerOn(middle + QPointF(i * 40.0, i * 40.0));
                bench.frame();
            }
        });
        bench.step("zoom 100% to 800% in 12 frames", [&] { zoom(bench, 1, 8, 12); });
        bench.step("zoom 800% to fit in 24 frames", [&] { zoom(bench, 8, fit, 24); });
    }
    if (wants("check")) {
        check(bench, bench.editor().picture(), middle + QPointF(-300, 200));
    }
    bench.step("idle after everything", [&] { bench.frame(3); });
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    try {
        return run(argc, argv);
    } catch (const std::exception &failure) {
        static_cast<void>(std::fputs(failure.what(), stderr));
        return 1;
    }
}
