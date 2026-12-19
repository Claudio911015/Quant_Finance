#include <gtest/gtest.h>
#include <qf/models/hullwhite_calibration.hpp>
#include <qf/math/daycount.hpp>
#include <qf/math/interpolation.hpp>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace qf::instruments;
using namespace qf::models;
using namespace qf::termstructure;

namespace {

constexpr double kTrueA = 0.12;
constexpr double kTrueSigma = 0.013;

const std::vector<std::pair<double, double>> kStarts = {
    {0.01, 0.003}, {0.5, 0.03}, {1.0, 0.005}};

YieldCurve curve()
{
    return YieldCurve({0.5, 1.0, 2.0, 5.0, 10.0},
                      {0.03, 0.035, 0.04, 0.05, 0.055},
                      qf::math::InterpolationMethod::CubicSpline);
}

CapFloorQuote capFloor(CapFloorType type, double strike, double maturity)
{
    CapFloorQuote q{type, 1e6, strike, maturity, 4.0, 0.0};
    q.marketPrice = CapFloor(type, q.notional, strike, maturity, q.frequency,
                             kTrueA, kTrueSigma).price(curve());
    return q;
}

SwaptionQuote swaption(SwaptionType type, double strike, double expiry, double tenor)
{
    SwaptionQuote q{type, 1e6, strike, expiry, tenor, 2.0, 0.0};
    q.marketPrice = Swaption(type, q.notional, strike, expiry, tenor, q.frequency,
                             kTrueA, kTrueSigma).price(curve());
    return q;
}

void expectRecovery(const std::vector<HullWhiteQuote>& quotes)
{
    for (const auto& [a0, sigma0] : kStarts) {
        SCOPED_TRACE(testing::Message() << "start a=" << a0 << " sigma=" << sigma0);
        const HullWhiteCalibration r = calibrateHullWhite(curve(), quotes, a0, sigma0);
        EXPECT_NEAR(r.a, kTrueA, 1e-6);
        EXPECT_NEAR(r.sigma, kTrueSigma, 1e-6);
        EXPECT_LT(r.rmse, 1e-6);
        EXPECT_FALSE(r.underdetermined);
    }
}

} // namespace

TEST(HullWhiteCalibration, RecoversParametersFromCapsAndFloors)
{
    expectRecovery({capFloor(CapFloorType::Cap, 0.045, 2.0),
                    capFloor(CapFloorType::Floor, 0.045, 3.0),
                    capFloor(CapFloorType::Cap, 0.05, 5.0),
                    capFloor(CapFloorType::Cap, 0.055, 10.0)});
}

TEST(HullWhiteCalibration, RecoversParametersFromSwaptions)
{
    expectRecovery({swaption(SwaptionType::Payer, 0.045, 1.0, 2.0),
                    swaption(SwaptionType::Receiver, 0.055, 2.0, 5.0),
                    swaption(SwaptionType::Payer, 0.06, 5.0, 5.0)});
}

TEST(HullWhiteCalibration, FlagsSingleInstrumentAsUnderdetermined)
{
    const HullWhiteCalibration r =
        calibrateHullWhite(curve(), {capFloor(CapFloorType::Cap, 0.05, 5.0)});
    EXPECT_TRUE(r.underdetermined);
    EXPECT_LT(r.rmse, 1e-6);
}

TEST(HullWhiteCalibration, RejectsImpossiblePrices)
{
    const CapFloorQuote good = capFloor(CapFloorType::Cap, 0.05, 5.0);
    // Negative, above the model's maximum, and below the intrinsic value of a deep ITM cap.
    for (double bad : {-1.0, 0.0, 1e9}) {
        CapFloorQuote q = good;
        q.marketPrice = bad;
        EXPECT_THROW(calibrateHullWhite(curve(), {good, q}), std::invalid_argument) << bad;
    }
    CapFloorQuote belowIntrinsic = capFloor(CapFloorType::Cap, 0.01, 5.0);
    belowIntrinsic.marketPrice *= 0.1;
    EXPECT_THROW(calibrateHullWhite(curve(), {good, belowIntrinsic}), std::invalid_argument);
}

TEST(HullWhiteCalibration, InconsistentPricesTerminateWithLargeError)
{
    // The same contract at two premia: no (a, sigma) fits both.
    const CapFloorQuote low = capFloor(CapFloorType::Cap, 0.05, 5.0);
    CapFloorQuote high = low;
    high.marketPrice *= 2.0;
    // With x = model / p the objective is (x − 1)² + (x/2 − 1)², minimal at x = 1.2,
    // with errors 0.2 and −0.4: rmse = sqrt(0.20 / 2) = sqrt(0.1).
    EXPECT_NEAR(calibrateHullWhite(curve(), {low, high}).rmse, std::sqrt(0.1), 1e-6);
}

TEST(HullWhiteCalibration, AcceptsPremiumNearTheLowerBoundFromAnyStart)
{
    // At-the-money caplet on [0.5, 1] (the one starting today is worth zero), priced
    // at a high a and the minimum sigma: below the price at (a = 0.1, minimum sigma).
    const double tau = qf::math::periodFraction(2.0, qf::math::DayCountConvention::ACT_365);
    const double strike = (curve().discountFactor(0.5) / curve().discountFactor(1.0) - 1.0) / tau;
    CapFloorQuote q{CapFloorType::Cap, 1e6, strike, 1.0, 2.0, 0.0};
    q.marketPrice = CapFloor(q.type, q.notional, strike, q.maturity, q.frequency,
                             0.5, 1e-6).price(curve());
    for (double a0 : {0.1, 1.0}) {
        SCOPED_TRACE(a0);
        EXPECT_LT(calibrateHullWhite(curve(), {q}, a0, 0.01).rmse, 1e-6);
    }
}

TEST(HullWhiteCalibration, RejectsBadInput)
{
    const CapFloorQuote good = capFloor(CapFloorType::Cap, 0.05, 5.0);
    EXPECT_THROW(calibrateHullWhite(curve(), {}), std::invalid_argument);
    EXPECT_THROW(calibrateHullWhite(curve(), {good}, -0.1, 0.01), std::invalid_argument);
    EXPECT_THROW(calibrateHullWhite(curve(), {good}, 0.1, 0.0), std::invalid_argument);
}
