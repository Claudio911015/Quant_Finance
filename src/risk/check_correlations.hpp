#pragma once
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace qf::risk::detail {

/// Throws std::invalid_argument unless the square matrix `rho` has unit diagonal,
/// is symmetric and has |rho_ij| <= 1, all within 1e-12. NaN entries are rejected.
/// Positive semidefiniteness is not checked.
inline void checkCorrelations(const std::vector<std::vector<double>>& rho, const std::string& caller)
{
    constexpr double tol = 1e-12;
    for (std::size_t i = 0; i < rho.size(); ++i) {
        if (!(std::fabs(rho[i][i] - 1.0) <= tol))
            throw std::invalid_argument(caller + ": correlation diagonal must be 1");
        for (std::size_t j = 0; j < i; ++j) {
            if (!(std::fabs(rho[i][j] - rho[j][i]) <= tol))
                throw std::invalid_argument(caller + ": correlation matrix must be symmetric");
            if (!(std::fabs(rho[i][j]) <= 1.0 + tol))
                throw std::invalid_argument(caller + ": correlations must be in [-1, 1]");
        }
    }
}

} // namespace qf::risk::detail
