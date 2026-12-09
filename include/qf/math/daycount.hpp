#pragma once
#include <string_view>

namespace qf::math {

/// @brief Industry-standard day-count conventions.
enum class DayCountConvention {
    ACT_360,        ///< Actual/360 — money-market instruments (LIBOR, Euribor, OIS)
    ACT_365,        ///< Actual/365 Fixed — GBP, JPY fixed-income; current library default
    ACT_ACT_ISDA,   ///< Actual/Actual (ISDA) — government bond standard
    THIRTY_360,     ///< 30/360 Bond Basis — US and EUR corporate bonds
};

/// @brief Accrual-period fraction τ for a single uniform coupon period.
///
/// Since the library works with fractional years and payment frequency rather
/// than calendar dates, actual days per period are approximated as 365/frequency.
///
/// | Convention   | τ formula                        |
/// |--------------|----------------------------------|
/// | ACT/360      | 365 / (360 × frequency)          |
/// | ACT/365      | 1   / frequency                  |
/// | ACT/ACT ISDA | 1   / frequency  (≈ 365/365/f)  |
/// | 30/360       | 1   / frequency  (30-day months) |
///
/// @param frequency  Coupon periods per year (e.g. 2 = semi-annual, 4 = quarterly).
/// @param dcc        Day-count convention to apply.
/// @return           Accrual fraction τ in years.
[[nodiscard]] double periodFraction(double frequency, DayCountConvention dcc);

/// @brief Year fraction from an actual calendar-day count.
///
/// @note THIRTY_360 and ACT_ACT_ISDA need calendar dates (30-day-month
///       adjustment; split by calendar year) and throw std::logic_error here.
///       Use periodFraction() for uniform schedules. OisSwap, XccySwap and
///       bootstrapOis reject both conventions up front.
///
/// @param actualDays  Number of calendar days in the accrual period.
/// @param dcc         ACT_360 or ACT_365.
/// @return            Year fraction tau.
/// @throws std::logic_error if dcc is THIRTY_360 or ACT_ACT_ISDA.
double yearFraction(int actualDays, DayCountConvention dcc);

/// @brief Parse a day-count convention from its canonical string name.
///
/// Recognised strings (case-insensitive):
///   "ACT/360", "ACTUAL/360"
///   "ACT/365", "ACTUAL/365", "ACT/365 FIXED", "ACTUAL/365 FIXED"
///   "ACT/ACT", "ACT/ACT ISDA", "ACTUAL/ACTUAL", "ACTUAL/ACTUAL ISDA"
///   "30/360", "THIRTY/360", "30E/360", "BOND BASIS"
///
/// @throws std::invalid_argument if the string is not recognised.
DayCountConvention dayCountFromString(std::string_view s);

/// @brief Return the canonical name string for a day-count convention.
[[nodiscard]] const char* dayCountName(DayCountConvention dcc);

} // namespace qf::math
