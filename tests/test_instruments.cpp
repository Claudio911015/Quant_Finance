#include <gtest/gtest.h>
#include <qf/instruments/bond.hpp>
#include <qf/instruments/swap.hpp>
#include <qf/termstructure/yieldcurve.hpp>
#include <qf/core/market_environment.hpp>
#include <cmath>

using namespace qf::instruments;
using namespace qf::termstructure;
using namespace qf::math;

namespace {
    // Flat curve helper
    YieldCurve flatCurve(double rate) {
        return YieldCurve({0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 30.0},
                          {rate, rate, rate, rate, rate, rate, rate},
                          InterpolationMethod::Linear);
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Bond pricing
// ═══════════════════════════════════════════════════════════════════════════

TEST(Bond, ParPriceWhenCouponEqualsYield) {
    // Under continuous discounting, par pricing holds when coupon_rate = freq*(exp(r/freq)-1),
    // not when coupon_rate == r.  Verify with the analytically correct par coupon.
    double r = 0.05, freq = 2.0;
    double par_coupon_rate = freq * (std::exp(r / freq) - 1.0); // ≈ 0.050626
    auto curve = flatCurve(r);
    Bond bond(1000.0, par_coupon_rate, 10, freq);
    EXPECT_NEAR(bond.price(curve), 1000.0, 1e-6);
}

TEST(Bond, PremiumWhenCouponAboveYield) {
    // Coupon 6% > yield 5% → price > par
    auto curve = flatCurve(0.05);
    Bond bond(1000.0, 0.06, 10, 2.0);
    EXPECT_GT(bond.price(curve), 1000.0);
}

TEST(Bond, DiscountWhenCouponBelowYield) {
    // Coupon 4% < yield 5% → price < par
    auto curve = flatCurve(0.05);
    Bond bond(1000.0, 0.04, 10, 2.0);
    EXPECT_LT(bond.price(curve), 1000.0);
}

TEST(Bond, ZeroCouponBondAnalytical) {
    // Zero coupon bond: price = face * exp(-r * T)
    double r = 0.05, T = 5.0, face = 1000.0;
    auto curve = flatCurve(r);
    Bond zcb(face, 0.0, 1, 1.0 / T);  // 1 period at T years
    double expected = face * std::exp(-r * T);
    EXPECT_NEAR(zcb.price(curve), expected, 1e-4);
}

TEST(Bond, PriceDecreaseAsYieldIncrease) {
    Bond bond(1000.0, 0.05, 10, 2.0);
    double p1 = bond.price(flatCurve(0.04));
    double p2 = bond.price(flatCurve(0.06));
    EXPECT_GT(p1, p2);
}

// ═══════════════════════════════════════════════════════════════════════════
// YTM round-trip
// ═══════════════════════════════════════════════════════════════════════════

TEST(Bond, YTMRoundTrip) {
    // Price a bond then recover YTM — must match original yield curve rate
    double rate = 0.055;
    auto curve = flatCurve(rate);
    Bond bond(1000.0, 0.06, 10, 2.0);
    double price = bond.price(curve);
    double ytm   = bond.yield(price);
    // Re-price using flat curve at recovered YTM
    double reprice = bond.price(flatCurve(ytm));
    EXPECT_NEAR(reprice, price, 1e-4);
}

TEST(Bond, YTMEqualsRateAtPar) {
    double rate = 0.05;
    auto curve = flatCurve(rate);
    Bond bond(1000.0, rate, 10, 2.0);
    double ytm = bond.yield(bond.price(curve));
    EXPECT_NEAR(ytm, rate, 1e-6);
}

// ═══════════════════════════════════════════════════════════════════════════
// Duration & Convexity
// ═══════════════════════════════════════════════════════════════════════════

TEST(Bond, DurationPositive) {
    auto curve = flatCurve(0.05);
    Bond bond(1000.0, 0.05, 10, 2.0);
    EXPECT_GT(bond.duration(curve), 0.0);
}

TEST(Bond, DurationLessThanMaturity) {
    // Modified duration < maturity (coupon bond)
    auto curve = flatCurve(0.05);
    Bond bond(1000.0, 0.05, 10, 2.0); // 5yr
    EXPECT_LT(bond.duration(curve), 5.0);
}

TEST(Bond, LongerBondHasHigherDuration) {
    auto curve = flatCurve(0.05);
    Bond short_bond(1000.0, 0.05, 4,  2.0); // 2yr
    Bond long_bond (1000.0, 0.05, 10, 2.0); // 5yr
    EXPECT_GT(long_bond.duration(curve), short_bond.duration(curve));
}

TEST(Bond, ConvexityPositive) {
    auto curve = flatCurve(0.05);
    Bond bond(1000.0, 0.05, 10, 2.0);
    EXPECT_GT(bond.convexity(curve), 0.0);
}

// ═══════════════════════════════════════════════════════════════════════════
// Invalid inputs
// ═══════════════════════════════════════════════════════════════════════════

TEST(Bond, InvalidPeriodsThrows) {
    EXPECT_THROW(Bond(1000.0, 0.05, 0, 2.0), std::invalid_argument);
    EXPECT_THROW(Bond(1000.0, 0.05, -1, 2.0), std::invalid_argument);
}

TEST(Bond, InvalidFrequencyThrows) {
    EXPECT_THROW(Bond(1000.0, 0.05, 10, 0.0), std::invalid_argument);
}

// ═══════════════════════════════════════════════════════════════════════════
// Interest Rate Swap
// ═══════════════════════════════════════════════════════════════════════════

namespace {
    YieldCurve swapCurve() {
        return YieldCurve({0.5, 1.0, 2.0, 3.0, 5.0, 10.0, 20.0, 30.0},
                          {0.03, 0.035, 0.04, 0.042, 0.045, 0.05, 0.053, 0.054},
                          InterpolationMethod::CubicSpline);
    }
}

TEST(Swap, ParRateGivesZeroNPV) {
    auto curve = swapCurve();
    double parR = InterestRateSwap::parRate(5.0, 2.0, curve);
    InterestRateSwap swap(1e6, parR, 5.0, 2.0, SwapType::Payer);
    EXPECT_NEAR(swap.npv(curve), 0.0, 1e-6);
}

TEST(Swap, PayerReceiverSymmetry) {
    auto curve = swapCurve();
    InterestRateSwap payer(1e6, 0.04, 5.0, 2.0, SwapType::Payer);
    InterestRateSwap receiver(1e6, 0.04, 5.0, 2.0, SwapType::Receiver);
    EXPECT_NEAR(payer.npv(curve) + receiver.npv(curve), 0.0, 1e-10);
}

TEST(Swap, PayerPositiveWhenFixedBelowPar) {
    auto curve = swapCurve();
    double parR = InterestRateSwap::parRate(5.0, 2.0, curve);
    InterestRateSwap swap(1e6, parR - 0.01, 5.0, 2.0, SwapType::Payer);
    EXPECT_GT(swap.npv(curve), 0.0);
}

TEST(Swap, PayerNegativeWhenFixedAbovePar) {
    auto curve = swapCurve();
    double parR = InterestRateSwap::parRate(5.0, 2.0, curve);
    InterestRateSwap swap(1e6, parR + 0.01, 5.0, 2.0, SwapType::Payer);
    EXPECT_LT(swap.npv(curve), 0.0);
}

TEST(Swap, AnnuityPositive) {
    auto curve = swapCurve();
    InterestRateSwap swap(1e6, 0.04, 5.0, 2.0, SwapType::Payer);
    EXPECT_GT(swap.annuity(curve), 0.0);
}

TEST(Swap, LongerSwapHasLargerAnnuity) {
    auto curve = swapCurve();
    InterestRateSwap short_swap(1e6, 0.04, 2.0, 2.0, SwapType::Payer);
    InterestRateSwap long_swap(1e6, 0.04, 10.0, 2.0, SwapType::Payer);
    EXPECT_GT(long_swap.annuity(curve), short_swap.annuity(curve));
}

TEST(Swap, ParRateOnFlatCurve) {
    // On a flat curve, par rate ≈ the zero rate (approximately for continuous)
    auto flat = flatCurve(0.05);
    double parR = InterestRateSwap::parRate(5.0, 2.0, flat);
    EXPECT_NEAR(parR, 0.05, 0.005); // within 50bps due to compounding convention
}

TEST(Swap, NPVScalesWithNotional) {
    auto curve = swapCurve();
    InterestRateSwap s1(1e6, 0.04, 5.0, 2.0, SwapType::Payer);
    InterestRateSwap s2(2e6, 0.04, 5.0, 2.0, SwapType::Payer);
    EXPECT_NEAR(s2.npv(curve), 2.0 * s1.npv(curve), 1e-8);
}

TEST(Swap, InvalidParamsThrow) {
    EXPECT_THROW(InterestRateSwap(0.0, 0.04, 5.0, 2.0, SwapType::Payer),
                 std::invalid_argument);
    EXPECT_THROW(InterestRateSwap(1e6, 0.04, 0.0, 2.0, SwapType::Payer),
                 std::invalid_argument);
    EXPECT_THROW(InterestRateSwap(1e6, 0.04, 5.0, 0.0, SwapType::Payer),
                 std::invalid_argument);
}

TEST(Swap, LegAndSwapPV) {
    auto curve = swapCurve();
    const double N = 1e6;
    const double K = InterestRateSwap::parRate(5, 1, curve);
    Leg payLeg("USD", "ACT/365", N, 5.0, K, 0.0, false);
    Leg receiveLeg("USD", "ACT/365", N, 5.0, 0.0, 0.0, true);
    Swap swap(payLeg, receiveLeg, SwapLegType::FixedFloating);

    // Pay fixed at the par rate, receive floating: NPV = 0.
    EXPECT_NEAR(swap.npv(curve), 0.0, 1e-6 * N);
    EXPECT_NEAR(swap.pv(curve), 0.0, 1e-6 * N);

    // Through a base reference, a payer IRS gives the same number as its own npv.
    InterestRateSwap irs(N, 0.04, 5.0, 1.0, SwapType::Payer);
    qf::core::MarketEnvironment env(curve);
    EXPECT_NEAR(static_cast<const Swap&>(irs).npv(env), irs.npv(env), 1e-8);
}

// ═══════════════════════════════════════════════════════════════════════════
// ScheduledLeg tests
// ═══════════════════════════════════════════════════════════════════════════

TEST(ScheduledLeg, RegularEqualsIRS) {
    // 5Y annual fixed leg at 4% on flat 4% curve.
    // ScheduledLeg::calculatePV (fixed) includes coupon CFs + final notional.
    // Leg::calculatePV (fixed) does the same — compare them directly.
    YieldCurve curve({0.5,1,2,3,4,5}, {0.04,0.04,0.04,0.04,0.04,0.04});
    qf::core::MarketEnvironment env(curve);

    // Reference: Leg fixed PV (includes notional at maturity, ACT/365 → tau=1.0 annual)
    Leg ref("USD", DayCountConvention::ACT_365, 1e6, 5.0, 0.04, 0.0, false, 1.0);
    double ref_pv = ref.calculatePV(env);

    // ScheduledLeg with same regular schedule (tau = 1.0 per annual period)
    std::vector<double> times = {1.0, 2.0, 3.0, 4.0, 5.0};
    ScheduledLeg leg = ScheduledLeg::makeFixed(1e6, 0.04, times);
    double scheduled_pv = leg.calculatePV(env);

    EXPECT_NEAR(scheduled_pv, ref_pv, 1e-4); // tight tolerance
}

TEST(ScheduledLeg, BrokenFirstPeriod) {
    // First period 0.25Y (broken stub), then 5 full annual periods → total 5.25Y
    YieldCurve curve({0.5,1,2,3,4,5,6}, {0.04,0.04,0.04,0.04,0.04,0.04,0.04});
    qf::core::MarketEnvironment env(curve);

    // Explicit schedule with broken first period
    std::vector<PeriodSpec> sched = {
        {0.25, 0.25, 1e6},   // broken: 3-month stub
        {1.25, 1.0,  1e6},
        {2.25, 1.0,  1e6},
        {3.25, 1.0,  1e6},
        {4.25, 1.0,  1e6},
        {5.25, 1.0,  1e6},
    };
    ScheduledLeg leg(0.04, /*paysFixed=*/true, sched);
    double pv = leg.calculatePV(env);

    // PV should be positive (fixed leg value) and roughly near par on flat curve
    EXPECT_GT(pv, 0.0);
    EXPECT_NEAR(pv / 1e6, 1.0, 0.05);  // should be close to 1 (notional value ≈ par)
}

TEST(ScheduledLeg, Amortizing) {
    // Notional steps down 20% per year: 1M, 800k, 600k, 400k, 200k
    YieldCurve curve({1,2,3,4,5}, {0.04,0.04,0.04,0.04,0.04});
    qf::core::MarketEnvironment env(curve);

    std::vector<PeriodSpec> sched = {
        {1.0, 1.0, 1e6},
        {2.0, 1.0, 8e5},
        {3.0, 1.0, 6e5},
        {4.0, 1.0, 4e5},
        {5.0, 1.0, 2e5},
    };
    ScheduledLeg fixed_leg(0.04, /*paysFixed=*/true, sched);
    double pv = fixed_leg.calculatePV(env);

    // Manual check: PV = Σᵢ Nᵢ×K×τᵢ×P(0,tᵢ) + N_last×P(0,T)
    double expected = 0.0;
    double K = 0.04;
    std::vector<double> notionals = {1e6, 8e5, 6e5, 4e5, 2e5};
    for (int i = 0; i < 5; ++i) {
        double t = i + 1.0;
        expected += notionals[i] * K * 1.0 * curve.discountFactor(t);
    }
    expected += notionals[4] * curve.discountFactor(5.0);  // final notional

    EXPECT_NEAR(pv, expected, 1.0);  // within $1
}

TEST(ScheduledLeg, AmortizingFloating) {
    // Floating amortizing leg: constant notional → should equal N*(1 - P(0,T))
    using namespace qf::instruments;
    using namespace qf::termstructure;
    YieldCurve curve({1,2,3,4,5}, {0.04,0.04,0.04,0.04,0.04});
    qf::core::MarketEnvironment env(curve);

    std::vector<double> times = {1.0, 2.0, 3.0, 4.0, 5.0};
    ScheduledLeg leg = ScheduledLeg::makeFloating(1e6, /*spread=*/0.0, times);
    double pv = leg.calculatePV(env);

    // For constant notional floating leg: PV = N * (1 - P(0,T))
    double expected = 1e6 * (1.0 - curve.discountFactor(5.0));
    EXPECT_NEAR(pv, expected, 1.0); // within $1
}

TEST(ScheduledLeg, SpreadOnFixedLegThrows) {
    std::vector<PeriodSpec> sched = {{1.0, 1.0, 1e6}, {2.0, 1.0, 1e6}};
    EXPECT_THROW(ScheduledLeg(0.04, true, 0.01, sched), std::invalid_argument);
    EXPECT_NO_THROW(ScheduledLeg(0.04, true, 0.0, sched));
}

TEST(ScheduledLeg, FixedRateOnFloatingLegThrows) {
    std::vector<PeriodSpec> sched = {{1.0, 1.0, 1e6}, {2.0, 1.0, 1e6}};
    EXPECT_THROW(ScheduledLeg(0.04, false, sched), std::invalid_argument);
    EXPECT_THROW(ScheduledLeg(0.04, false, 0.01, sched), std::invalid_argument);
    EXPECT_NO_THROW(ScheduledLeg(0.0, false, sched));
}

// ═══════════════════════════════════════════════════════════════════════════
// ScheduledSwap tests
// ═══════════════════════════════════════════════════════════════════════════

TEST(ScheduledSwap, NPVZeroAtParRate) {
    // At par rate, NPV of a fixed-for-floating swap = 0
    using namespace qf::instruments;
    using namespace qf::termstructure;
    YieldCurve curve({1,2,3,4,5}, {0.04,0.04,0.04,0.04,0.04});
    qf::core::MarketEnvironment env(curve);

    // Par rate for 5Y annual on flat 4% curve
    double parRate = InterestRateSwap::parRate(5.0, 1.0, env);

    std::vector<double> times = {1.0, 2.0, 3.0, 4.0, 5.0};
    ScheduledLeg fixedLeg  = ScheduledLeg::makeFixed(1e6, parRate, times);
    ScheduledLeg floatLeg  = ScheduledLeg::makeFloating(1e6, 0.0, times);

    // Payer swap: pay fixed, receive float
    ScheduledSwap sw(fixedLeg, floatLeg);  // pay fixed, receive floating
    EXPECT_NEAR(sw.npv(env), 0.0, 1.0);  // NPV ≈ $0 at par rate
}

TEST(ScheduledSwap, CashFlowsLength) {
    // Cash flows vector has correct number of entries
    using namespace qf::instruments;
    using namespace qf::termstructure;
    YieldCurve curve({1,2,3,4,5}, {0.04,0.04,0.04,0.04,0.04});
    qf::core::MarketEnvironment env(curve);

    std::vector<double> times = {1.0, 2.0, 3.0, 4.0, 5.0};
    ScheduledLeg fixedLeg = ScheduledLeg::makeFixed(1e6, 0.04, times);
    ScheduledLeg floatLeg = ScheduledLeg::makeFloating(1e6, 0.0, times);

    ScheduledSwap sw(fixedLeg, floatLeg);
    auto cfs = sw.cashFlows(env);

    // Both legs share the same dates → 5 unique dates
    EXPECT_EQ(cfs.size(), 5u);
    // Dates should be in ascending order
    for (std::size_t i = 1; i < cfs.size(); ++i)
        EXPECT_LT(cfs[i-1].first, cfs[i].first);
}

// ── Rejilla de pagos de la pata fija (periodo corto final) ──────────

TEST(Swap, AnnuityIncludesShortFinalPeriod) {
    auto curve = flatCurve(0.04);
    double expected = curve.discountFactor(1.0) + curve.discountFactor(2.0)
                    + 0.5 * curve.discountFactor(2.5);
    EXPECT_NEAR(InterestRateSwap::annuity(2.5, 1.0, curve), expected, 1e-12);
}

TEST(Swap, ParRateShortMaturityNeverInfOrNaN) {
    auto curve = flatCurve(0.04);
    try {
        double r = InterestRateSwap::parRate(0.25, 2.0, curve);
        EXPECT_TRUE(std::isfinite(r));
    } catch (const std::invalid_argument&) {
        SUCCEED();
    }
}

TEST(Swap, AnnuityKeepsCouponLostByTruncation) {
    // 0.29*100 = 28.999999999999996 must still give 29 periods, last at t = 0.29.
    auto curve = flatCurve(0.04);
    double expected = 0.0;
    for (int i = 1; i <= 29; ++i) expected += 0.01 * curve.discountFactor(i * 0.01);
    EXPECT_NEAR(InterestRateSwap::annuity(0.29, 100.0, curve), expected, 1e-12);
}

TEST(Swap, FixedLegDoesNotPayAfterMaturity) {
    auto curve = swapCurve();
    Leg leg("USD", DayCountConvention::ACT_365, 1e6, 2.5, 0.04, 0.0, false, 1.0);
    double expected = 1e6 * (0.04 * (curve.discountFactor(1.0) + curve.discountFactor(2.0)
                                     + 0.5 * curve.discountFactor(2.5))
                             + curve.discountFactor(2.5));
    EXPECT_NEAR(leg.calculatePV(qf::core::MarketEnvironment(curve)), expected, 1e-6);
}

TEST(Swap, ParRateFractionalMaturityZeroNPV) {
    auto curve = swapCurve();
    double par = InterestRateSwap::parRate(2.5, 1.0, curve);
    double expectedPar = (1.0 - curve.discountFactor(2.5))
        / (curve.discountFactor(1.0) + curve.discountFactor(2.0) + 0.5 * curve.discountFactor(2.5));
    EXPECT_NEAR(par, expectedPar, 1e-12);
    InterestRateSwap swap(1e6, par, 2.5, 1.0, SwapType::Payer);
    EXPECT_NEAR(swap.npv(curve), 0.0, 1e-8);
}
