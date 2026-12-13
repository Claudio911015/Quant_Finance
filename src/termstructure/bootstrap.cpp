#include <qf/termstructure/bootstrap.hpp>
#include <qf/math/rootfinding.hpp>
#include <cmath>
#include <stdexcept>
#include <string>

namespace qf::termstructure {

namespace {
constexpr double kSolveTol   = 1e-14;
constexpr int    kSolveMaxIt = 200;
constexpr double kZeroLo     = -0.5;   // search range for the new pillar's zero rate
constexpr double kZeroHi     = 2.0;
} // namespace

YieldCurve bootstrap(const std::vector<BootstrapInstrument>& instruments,
                     math::InterpolationMethod method)
{
    if (instruments.empty())
        throw std::invalid_argument("bootstrap: instruments vector is empty");

    if (method == math::InterpolationMethod::LogLinear)
        throw std::invalid_argument(
            "bootstrap: LogLinear interpolation is not supported (it interpolates the log of the "
            "zero rate, so the swaps would not reprice); use Linear or CubicSpline");

    // Per-instrument input checks: a bad input must throw, never return a wrong curve.
    for (std::size_t i = 0; i < instruments.size(); ++i) {
        const auto& inst = instruments[i];
        const std::string where = " (instrument " + std::to_string(i) + ")";
        if (!(inst.maturity > 0.0) || !std::isfinite(inst.maturity))
            throw std::invalid_argument("bootstrap: maturity must be positive and finite" + where);
        if (!std::isfinite(inst.rate))
            throw std::invalid_argument("bootstrap: rate must be finite" + where);
        if (inst.type == BootstrapInstrument::Swap) {
            if (i == 0)
                throw std::invalid_argument(
                    "bootstrap: a swap needs an earlier pillar; the first instrument must be a deposit" + where);
            if (!(inst.frequency > 0.0))
                throw std::invalid_argument("bootstrap: swap frequency must be positive" + where);
            const double periods = inst.maturity * inst.frequency;
            if (std::abs(periods - std::round(periods)) > 1e-9)
                throw std::invalid_argument(
                    "bootstrap: swap maturity is not on the 1/frequency payment grid" + where);
        }
    }

    // Verify sorted by maturity
    for (std::size_t i = 1; i < instruments.size(); ++i)
        if (instruments[i].maturity <= instruments[i - 1].maturity)
            throw std::invalid_argument("bootstrap: instruments must be sorted by increasing maturity");

    std::vector<double> maturities;
    std::vector<double> zeroRates;

    for (const auto& inst : instruments) {
        double T = inst.maturity;

        if (inst.type == BootstrapInstrument::Deposit) {
            // Deposit gives zero rate directly (continuous compounding)
            maturities.push_back(T);
            zeroRates.push_back(inst.rate);
        }
        else { // Swap (validated above: it always has at least one earlier pillar)
            // Par condition: R * sum_{i=1}^{n} dt * P(0, t_i) = 1 - P(0, T).
            // Solve for the zero rate z of the new pillar (T, z) so that the curve
            // built with the same `method` as the result prices the swap at par.
            const double R = inst.rate;
            const double dt = 1.0 / inst.frequency;
            const int nPayments = static_cast<int>(T * inst.frequency + 0.5);

            auto residual = [&](double z) {
                double annuity = 0.0;
                std::vector<double> m = maturities, r = zeroRates;
                m.push_back(T);
                r.push_back(z);
                YieldCurve curve(std::move(m), std::move(r), method);
                for (int i = 1; i < nPayments; ++i)
                    annuity += dt * curve.discountFactor(i * dt);
                const double dfT = curve.discountFactor(T);
                annuity += dt * dfT;
                return R * annuity - (1.0 - dfT);
            };

            if (residual(kZeroLo) * residual(kZeroHi) > 0.0)
                throw std::runtime_error("bootstrap: no zero rate solves the swap at T="
                                         + std::to_string(T));
            const double z = math::brent(residual, kZeroLo, kZeroHi, kSolveTol, kSolveMaxIt);
            maturities.push_back(T);
            zeroRates.push_back(z);
        }
    }

    return YieldCurve(maturities, zeroRates, method);
}

} // namespace qf::termstructure
