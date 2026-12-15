// Free-form SCPI remote control: the commands a network client sends to the GUI's TCP server
// (tcpserver.cpp listens on QHostAddress::Any with no authentication and feeds every received line to
// SCPI::input). Each line of the input goes to window->getSCPI()->input(), exactly as TCPServer does.
//
// One AppWindow is built once, as the GUI's main() does, with --no-gui (non-modal error boxes),
// --reset-preferences (defaults, never the user's settings) and --port 0 (ephemeral SCPI port, so
// parallel fuzzers never clash). No device is connected, as for a GUI started without hardware.
//
// Allow-list (docs: "for a command interpreter, allow-list commands"). SCPI::process splits a line on
// ';' and SCPINode::parse resolves the command name (first space-separated token, one leading ':'
// dropped, '?' suffix = query) down to a leaf command, which it matches with SCPI::match. The harness
// derives each command's leaf name the same way and runs the line only if every leaf matches an allowed
// name with that same SCPI::match and matches no denied name. Denied, and why:
//  - SAVE (setup, calibration, calkit): writes a file at a path taken from the input.
//  - LOAD (setup, calibration, calkit), FILE (calibration standard, matching network): read a file at
//    a path taken from the input (anything on the host, /dev/* included); each of these parsers has
//    its own file target (setup, calibration, calkit, touchstone).
//  - CONNect, DISConnect, LIST: scan USB and the network for devices and connect to them.
//  - PREFerences, APPLYPREFerences: change the process-wide preferences and store them to disk.
//  - UPDATE (firmware update file), PACKETLOG, TEMPeratures, HSRC_LPF and every command under the
//    MANual node (any non-leaf path element matching MANual): only registered while a device is
//    connected, so they never exist here; denied so they can never run. MANual:STArt/STOp/WINdow are
//    NOT denied by leaf name: SCPI::match also compares short forms, so that would drop
//    FREQuency:START, POWer:STOP, ACQuisition:STOP, STAtus and SA:ACQ:WINDow too.
//  - *WAI, *OPC: wait for a device operation to finish; with no device it never finishes, so *WAI would
//    stall the command queue for every later input.
// Leaf names are matched without their path, so TRACe:LIST (harmless) is denied along with DEV:LIST.
//
// Reset before every input (each input's result depends only on that input):
//  - "*RST", upstream's own reset (AppWindow::SetResetState + ResetReference): closes every mode,
//    which deletes their traces, markers, math, calibration, calkit and de-embedding, and recreates
//    the default VNA, Generator and SA modes with reset settings;
//  - the Ref in / Ref out combo boxes go back to their initial selection, as in the setup harness;
//  - "*CLS" and "*ESE 255" restore the SCPI status registers (SESR, OCAS, OPC query flag, ESE) to their
//    constructor values. The other SCPI flags are only set by the denied *WAI / *OPC.
// Kept on purpose: the window and the preferences (no allowed command changes them).
#include "fuzz_common.h"
#include "appwindow.h"
#include "scpi.h"
#include <QComboBox>
#include <QCoreApplication>
#include <QStringList>
#include <QToolBar>
#include <utility>
#include <vector>

static AppWindow *window;
static std::vector<std::pair<QComboBox *, int>> reference_boxes;  // initial Ref in / Ref out

static const char *const kAllowed[] = {
    "ACQuisition", "ACTivate", "ACTive", "ACTIVE", "ADCOVERload", "ADD", "AT", "AVAILable", "AVG",
    "AVGLEVel", "BUSy", "C0", "C1", "C2", "C3", "CENTer", "CFIRST", "CLEAR", "*CLS", "COMPONENT",
    "CPARallel", "DATA", "DCLOSS", "DELAY", "DELete", "DESCription", "DETector", "DWELLtime", "ENable",
    "*ESE", "*ESR", "FILEname", "FINished", "FREQuency", "FULL", "FWREVision", "HWREVision", "*IDN",
    "IFBW", "IMPedance", "IN", "L0", "L1", "L2", "L3", "LIMit", "LOSS", "LSERies", "*LST", "LVL",
    "MANufacturer", "MAXAmplitude", "MAXFrequency", "MAXHARMonicfrequency", "MAXIFBW", "MAXPoints",
    "MAXPOWer", "MAXRBW", "MEASure", "MINAmplitude", "MINFrequency", "MINIFBW", "MINPOWer", "MINRBW",
    "MODE", "NAME", "NEW", "NUMber", "OFFset", "OUT", "PARAMeter", "PAUSE", "PAUSED", "POINTS", "Port",
    "PORT", "POWer", "RBW", "RENAME", "RESET", "RESistance", "RESUME", "*RST", "RUN", "SERial", "SHORT",
    "SINGLE", "SPAN", "STANDARD", "START", "STOP", "SWAP", "SWEEP", "SWEEPTYPE", "TIME", "TOUCHSTONE",
    "TYPE", "UNLEVel", "UNLOcked", "VALue", "WINDow", "Z0", "ZERO",
};
static const char *const kDenied[] = {
    "SAVE", "LOAD", "FILE", "CONNect", "DISConnect", "LIST", "PREFerences", "APPLYPREFerences",
    "UPDATE", "PACKETLOG", "TEMPeratures", "HSRC_LPF", "*WAI", "*OPC",
};
// Nodes no command may pass through (matched against every path element before the leaf).
static const char *const kDeniedNodes[] = {"MANual"};

static bool leaf_allowed(const QString &leaf) {
    for (const char *d : kDenied)
        if (SCPI::match(d, leaf)) return false;
    for (const char *a : kAllowed)
        if (SCPI::match(a, leaf)) return true;
    return false;
}

// Every command SCPI::process would run from this line is allowed.
static bool line_allowed(const QString &line) {
    for (QString cmd : line.split(";")) {
        if (cmd.isEmpty()) continue;
        if (cmd[0] == ':') cmd.remove(0, 1);
        if (cmd.isEmpty()) continue;
        QString name = cmd.split(" ").front();
        if (name.endsWith('?')) name.chop(1);
        const QStringList path = name.split(":");
        for (int i = 0; i + 1 < path.size(); i++)  // the nodes; the leaf (e.g. KIT:MANufacturer) is not one
            for (const char *d : kDeniedNodes)
                if (SCPI::match(d, path[i])) return false;
        if (!leaf_allowed(path.back().toUpper())) return false;
    }
    return true;
}

// Run the queued events, then delete the objects closed modes left to deleteLater(): the harness never
// enters an event loop, so otherwise every reset would keep the old modes' widgets alive.
static void flush_events() {
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
    const char *tmp = getenv("TMPDIR");
    std::string dir = std::string(tmp && *tmp ? tmp : "/tmp") + "/librevna-fuzz-XXXXXX";
    char *d = mkdtemp(&dir[0]);
    if (d) {
        setenv("HOME", d, 1);
        setenv("XDG_CONFIG_HOME", d, 1);
    }
    setenv("QT_QPA_PLATFORM", "offscreen", 1);
    static int argc = 5;
    static char a0[] = "LibreVNA-GUI", a1[] = "--no-gui", a2[] = "--reset-preferences", a3[] = "--port",
                a4[] = "0";
    static char *argv[] = {a0, a1, a2, a3, a4, nullptr};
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
    SCPI *scpi = window->getSCPI();
    scpi->input("*RST");
    for (auto &[box, index] : reference_boxes) box->setCurrentIndex(index);
    scpi->input("*CLS");
    scpi->input("*ESE 255");
    flush_events();

    // TCPServer reads one line at a time, turns it into a QString as a C string (up to the first NUL)
    // and passes line.trimmed() on. No exception handler: the GUI has none around SCPI input either.
    const char *p = reinterpret_cast<const char *>(data), *end = p + size;
    while (p < end) {
        const char *nl = static_cast<const char *>(memchr(p, '\n', (size_t)(end - p)));
        const char *stop = nl ? nl : end;
        const char *nul = static_cast<const char *>(memchr(p, '\0', (size_t)(stop - p)));
        QString line = QString::fromUtf8(p, (qsizetype)((nul ? nul : stop) - p)).trimmed();
        p = nl ? nl + 1 : end;
        if (line.isEmpty() || !line_allowed(line)) continue;
        scpi->input(line);
        QCoreApplication::processEvents();
    }
    flush_events();
    return 0;
}
