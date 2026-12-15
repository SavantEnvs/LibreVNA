// Setup file (.setup JSON, the GUI's --setup option / "Open setup"): loaded through the remote
// control's :DEVice:SETUP:LOAD? <file> query (SCPI::input, as the SCPI TCP server feeds it), which calls
// AppWindow::LoadSetup, which
// recreates the VNA/Generator/SA modes, traces, math, markers, plots and de-embedding from it.
//
// One AppWindow is built once, as the GUI's main() does, with --no-gui (non-modal error boxes),
// --reset-preferences (defaults, never the user's settings) and --port 0 (the SCPI server gets an
// ephemeral port, so parallel fuzzers never clash). Kept on purpose across inputs: the window
// itself; LoadSetup first deletes every mode (and with them traces, markers and plots) and builds
// the state described by the file, so what one input loaded does not carry into the next.
// LoadSetup only sets the reference toolbar (Ref in / Ref out) when the file has a "Reference"
// object, so both combo boxes are put back to their initial selection before every input.
#include "fuzz_common.h"
#include "appwindow.h"
#include <QComboBox>
#include <QCoreApplication>
#include <QToolBar>
#include <utility>
#include <vector>

static AppWindow *window;
static std::vector<std::pair<QComboBox *, int>> reference_boxes;  // initial Ref in / Ref out

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    const char *tmp = getenv("TMPDIR");
    std::string dir = std::string(tmp && *tmp ? tmp : "/tmp") + "/librevna-fuzz-XXXXXX";
    char *d = mkdtemp(&dir[0]);
    if (d) {
        setenv("HOME", d, 1);
        setenv("XDG_CONFIG_HOME", d, 1);
    }
    setenv("QT_QPA_PLATFORM", "offscreen", 1);
    static int argc = 6;
    static char a0[] = "LibreVNA-GUI", a1[] = "--no-gui", a2[] = "--reset-preferences",
                a3[] = "--port", a4[] = "0", a5[] = "-platform";
    static char *argv[] = {a0, a1, a2, a3, a4, a5, nullptr};
    argc = 5;  // a5 unused: QT_QPA_PLATFORM selects offscreen
    static QApplication *app = new QApplication(argc, argv);
    QCoreApplication::setOrganizationName("LibreVNA");
    QCoreApplication::setApplicationName("LibreVNA-GUI");
    window = new AppWindow;
    if (auto *tb = window->findChild<QToolBar *>("Reference Toolbar")) {
        for (auto *box : tb->findChildren<QComboBox *>()) reference_boxes.emplace_back(box, box->currentIndex());
    }
    if (reference_boxes.size() != 2) abort();  // the toolbar layout this harness resets has changed
    (void)app;
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    std::string path = fuzz_write_tmp(data, size, ".setup");
    if (path.empty()) return 0;
    for (auto &[box, index] : reference_boxes) box->setCurrentIndex(index);
    // No try/catch: neither LoadSetup(json) nor any of its callers (the SCPI LOAD lambda, --setup,
    // "Open setup", the TCP server) catches exceptions, so one the GUI would die from is a crash here.
    window->getSCPI()->input(":DEV:SETUP:LOAD? " + QString::fromStdString(path));
    QCoreApplication::processEvents();
    unlink(path.c_str());
    return 0;
}
