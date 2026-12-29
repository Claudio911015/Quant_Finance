#include <qf/models/hullwhite.hpp>
#include <cmath>
#include <random>
#include <stdexcept>

namespace qf::models {

HullWhite::HullWhite(double a, double sigma, const termstructure::YieldCurve& curve)
    : a_(a), sigma_(sigma), curve_(curve)
{
    if (a <= 0.0)
        throw std::invalid_argument("HullWhite: mean reversion speed a must be positive");
    if (sigma <= 0.0)
        throw std::invalid_argument("HullWhite: volatility sigma must be positive");
}

double HullWhite::B(double T) const
{
    return (1.0 - std::exp(-a_ * T)) / a_;
}

double HullWhite::bondPrice(double T) const
{
    if (T <= 0.0)
        throw std::invalid_argument("HullWhite::bondPrice: T must be positive");
    // By construction, Hull-White matches the market curve at t=0
    return curve_.discountFactor(T);
}

double HullWhite::zeroRate(double T) const
{
    if (T <= 0.0)
        throw std::invalid_argument("HullWhite::zeroRate: T must be positive");
    return curve_.zeroRate(T);
}

std::vector<double> HullWhite::simulate(double T, int steps, unsigned seed) const
{
    if (T <= 0.0 || steps <= 0)
        throw std::invalid_argument("HullWhite::simulate: T and steps must be positive");

    std::mt19937_64 rng(seed);
    std::normal_distribution<double> N(0.0, 1.0);
    const double dt = T / steps;
    // r(t) = x(t) + alpha(t), with dx = -a x dt + sigma dW, x(0) = 0 (Brigo & Mercurio 2006, eq. 3.36, 3.38).
    // x uses its exact Gaussian transition; the forward curve is never differentiated.
    const double decay = std::exp(-a_ * dt);
    const double stdev = sigma_ * std::sqrt((1.0 - std::exp(-2.0 * a_ * dt)) / (2.0 * a_));
    const auto alpha = [this](double t) {
        const double f0t = curve_.forwardRate(t, t + 1e-5); // right-hand forward at a pillar
        const double sB = sigma_ * B(t);
        return f0t + 0.5 * sB * sB;
    };
    std::vector<double> path(steps + 1);
    path[0] = alpha(0.0);
    double x = 0.0;
    for (int i = 1; i <= steps; ++i) {
        x = x * decay + stdev * N(rng);
        path[i] = x + alpha(i * dt);
    }
    return path;
}

double HullWhite::conditionalBondPrice(double t, double T, double r_t) const
{
    if (T <= t)
        throw std::invalid_argument(
            "HullWhite::conditionalBondPrice: T must be > t");

    // Special case: at t≈0 the model reproduces the initial curve exactly
    if (t < 1e-6)
        return curve_.discountFactor(T);

    double tau   = T - t;
    double B_tT  = (1.0 - std::exp(-a_ * tau)) / a_;

    // Instantaneous forward rate from the initial market curve at t
    const double eps = 1e-5;
    double t0 = std::max(t, eps);
    double f0t = curve_.forwardRate(t0, t0 + eps);

    // ln A(t,T) — deterministic part of the H-W bond price formula
    double lnA = std::log(curve_.discountFactor(T) / curve_.discountFactor(t))
               + B_tT * f0t
               - (sigma_ * sigma_ / (4.0 * a_))
                 * B_tT * B_tT * (1.0 - std::exp(-2.0 * a_ * t));

    return std::exp(lnA - B_tT * r_t);
}

} // namespace qf::models
