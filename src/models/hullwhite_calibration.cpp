#include <qf/models/hullwhite_calibration.hpp>
#include <qf/math/optimization.hpp>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace qf::models {

namespace {

constexpr double kMinA = 1e-6, kMaxA = 5.0;
constexpr double kMinSigma = 1e-6, kMaxSigma = 1.0;

double modelPrice(const CapFloorQuote& q, const termstructure::YieldCurve& curve,
                  double a, double sigma)
{
    return instruments::CapFloor(q.type, q.notional, q.strike, q.maturity, q.frequency,
                                 a, sigma, q.dcc).price(curve);
}

double modelPrice(const SwaptionQuote& q, const termstructure::YieldCurve& curve,
                  double a, double sigma)
{
    return instruments::Swaption(q.type, q.notional, q.strike, q.expiry, q.swapTenor,
                                 q.frequency, a, sigma, q.dcc).price(curve);
}

bool inBounds(double a, double sigma)
{
    return a >= kMinA && a <= kMaxA && sigma >= kMinSigma && sigma <= kMaxSigma;
}

} // namespace

HullWhiteCalibration calibrateHullWhite(const termstructure::YieldCurve& curve,
                                        const std::vector<HullWhiteQuote>& quotes,
                                        double initialA, double initialSigma)
{
    if (quotes.empty())
        throw std::invalid_argument("calibrateHullWhite: no quotes");
    if (!inBounds(initialA, initialSigma))
        throw std::invalid_argument("calibrateHullWhite: starting point out of bounds");

    auto price = [&](const HullWhiteQuote& quote, double a, double sigma) {
        return std::visit([&](const auto& q) { return modelPrice(q, curve, a, sigma); }, quote);
    };
    auto market = [](const HullWhiteQuote& quote) {
        return std::visit([](const auto& q) { return q.marketPrice; }, quote);
    };

    // Premia grow with sigma and fall with a, so each quote must lie between the
    // price at (maximum a, minimum sigma) and the price at (minimum a, maximum sigma).
    for (std::size_t i = 0; i < quotes.size(); ++i) {
        const double p = market(quotes[i]);
        const std::string name = "calibrateHullWhite: quote " + std::to_string(i);
        if (!(p > 0.0) || !std::isfinite(p))
            throw std::invalid_argument(name + " has a premium that is not positive and finite");
        const double lowest  = price(quotes[i], kMaxA, kMinSigma);
        const double highest = price(quotes[i], kMinA, kMaxSigma);
        if (p < lowest * (1.0 - 1e-8) || p > highest)
            throw std::invalid_argument(
                name + " has an impossible premium " + std::to_string(p)
                + ": the model range is [" + std::to_string(lowest) + ", "
                + std::to_string(highest) + "]");
    }

    double a = initialA, sigma = initialSigma;
    auto sse = [&](double trialA, double trialSigma) {
        if (!inBounds(trialA, trialSigma))
            return std::numeric_limits<double>::infinity();
        double sum = 0.0;
        for (const HullWhiteQuote& q : quotes) {
            const double err = price(q, trialA, trialSigma) / market(q) - 1.0;
            sum += err * err;
        }
        return sum;
    };

    // The simplex works on log-offsets from the current best point, so a and sigma
    // stay positive and the initial step does not depend on their magnitude.
    // Restarting recovers from a simplex that collapsed short of the minimum.
    double best = sse(a, sigma);
    bool converged = false;
    for (int restart = 0; restart < 10; ++restart) {
        const math::OptimResult opt = math::nelderMead(
            [&](const std::vector<double>& y) {
                return sse(a * std::exp(y[0]), sigma * std::exp(y[1]));
            },
            {0.0, 0.0}, 1e-12, 2000, 0.25);
        converged = opt.converged;
        if (!(opt.fmin < best))
            break;
        a *= std::exp(opt.x[0]);
        sigma *= std::exp(opt.x[1]);
        best = opt.fmin;
    }

    HullWhiteCalibration result;
    result.a = a;
    result.sigma = sigma;
    result.rmse = std::sqrt(best / static_cast<double>(quotes.size()));
    result.converged = converged;
    result.underdetermined = quotes.size() < 2;
    return result;
}

} // namespace qf::models
