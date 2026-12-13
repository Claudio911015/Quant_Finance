#pragma once
#include <vector>
#include <qf/termstructure/yieldcurve.hpp>
#include <qf/math/interpolation.hpp>

namespace qf::termstructure {

struct BootstrapInstrument {
    double maturity;
    double rate;        // quoted rate (zero rate for deposits, par coupon for swaps)
    enum Type { Deposit, Swap } type;
    double frequency;   // payments per year (for swaps, e.g. 2 = semi-annual)
};

// Bootstrap a yield curve from market instruments.
// Instruments must be sorted by maturity.
// Deposits give zero rates directly; swap par rates are iteratively stripped
// to extract discount factors and zero rates at each maturity. Each swap pillar
// is solved (Brent) on a curve built with the same `method` as the result, so the
// swap prices at par on that curve. Every swap reprices exactly with Linear (a
// local method). With CubicSpline a later pillar can move earlier segments, so
// earlier swaps reprice only approximately. LogLinear is rejected: Interpolator
// applies it to the log of the zero rate (NaN for non-positive rates), so the
// solve would silently return a curve that does not reprice.
// @throws std::invalid_argument if `instruments` is empty, not sorted by strictly
//         increasing maturity, or `method` is LogLinear; if any instrument has a
//         maturity that is not positive and finite, or a non-finite rate; if a swap
//         is the first instrument (it has no earlier pillar); if a swap frequency is
//         not positive; or if a swap's maturity * frequency is not an integer within
//         1e-9 (the maturity is off the 1/frequency payment grid).
// @throws std::runtime_error if a swap pillar has no root in the search range.
YieldCurve bootstrap(const std::vector<BootstrapInstrument>& instruments,
                     math::InterpolationMethod method = math::InterpolationMethod::CubicSpline);

} // namespace qf::termstructure
