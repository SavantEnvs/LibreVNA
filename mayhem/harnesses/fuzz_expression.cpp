// Trace math expressions (vendored muparserx): parsed and evaluated the way
// Traces/Math/expression.cpp sets the parser up.
#include <cstdint>
#include <string>
#include "Traces/Math/parser/mpParser.h"

using namespace mup;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > 4096) return -1;
    std::string expr(reinterpret_cast<const char *>(data), size);
    try {
        ParserX p(pckCOMMON | pckUNIT | pckCOMPLEX);
        Value x(std::complex<double>(1.5, -0.5)), f(1000.5), w(6283.5), t(0.25), d(0.3), P(-10.0);
        p.DefineVar("x", Variable(&x));
        p.DefineVar("f", Variable(&f));
        p.DefineVar("w", Variable(&w));
        p.DefineVar("t", Variable(&t));
        p.DefineVar("d", Variable(&d));
        p.DefineVar("P", Variable(&P));
        p.SetExpr(expr);
        Value r = p.Eval();
        (void)r.GetType();
    } catch (const ParserError &) {
    }
    return 0;
}
