#pragma once
#include <variant>
#include <vector>
#include <qf/instruments/capfloor.hpp>
#include <qf/instruments/swaption.hpp>
#include <qf/termstructure/yieldcurve.hpp>

namespace qf::models {

/// Market quote of a cap or floor (contract terms of instruments::CapFloor).
struct CapFloorQuote {
    instruments::CapFloorType type;
    double notional;
    double strike;
    double maturity;    ///< Total tenor in years.
    double frequency;   ///< Payment periods per year.
    double marketPrice; ///< Observed premium (present value).
    math::DayCountConvention dcc = math::DayCountConvention::ACT_365;
};

/// Market quote of a European swaption (contract terms of instruments::Swaption).
struct SwaptionQuote {
    instruments::SwaptionType type;
    double notional;
    double strike;
    double expiry;      ///< Option expiry in years.
    double swapTenor;   ///< Tenor of the underlying swap in years.
    double frequency;   ///< Payment periods per year.
    double marketPrice; ///< Observed premium (present value).
    math::DayCountConvention dcc = math::DayCountConvention::ACT_365;
};

using HullWhiteQuote = std::variant<CapFloorQuote, SwaptionQuote>;

/// Outcome of a Hull-White calibration.
struct HullWhiteCalibration {
    double a = 0.0;      ///< Mean-reversion speed.
    double sigma = 0.0;  ///< Short-rate volatility.
    double rmse = 0.0;   ///< Root mean square of the relative errors model/market − 1.
    bool converged = false;       ///< Optimizer convergence flag.
    /// True with fewer quotes than parameters (one quote): many (a, sigma) pairs
    /// reprice it, so the returned pair depends on the starting point.
    bool underdetermined = false;
};

/// @brief Calibrate Hull-White (a, sigma) to cap/floor and swaption premia.
///
/// Minimizes Σ_i (model_i / market_i − 1)² with math::nelderMead over
/// (ln a, ln sigma), restarting the simplex from the best point while it improves.
/// Model prices are CapFloor::price and Swaption::price. The search is bounded to
/// a ∈ [1e-6, 5] and sigma ∈ [1e-6, 1].
///
/// Only the number of quotes is checked for identification: repeated or nearly
/// equivalent quotes are not flagged as underdetermined.
///
/// @param curve        Initial yield curve.
/// @param quotes       Market instruments with their premia.
/// @param initialA     Starting mean-reversion speed, inside the bounds.
/// @param initialSigma Starting volatility, inside the bounds.
/// @return             Fitted a and sigma, relative RMSE and flags.
/// @throws std::invalid_argument if there are no quotes, the start is out of bounds,
///         a contract is invalid, a premium is not positive and finite, or a premium
///         lies outside the range the model can produce within the bounds.
HullWhiteCalibration calibrateHullWhite(const termstructure::YieldCurve& curve,
                                        const std::vector<HullWhiteQuote>& quotes,
                                        double initialA = 0.1,
                                        double initialSigma = 0.01);

} // namespace qf::models
