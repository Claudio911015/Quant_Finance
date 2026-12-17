// Reproducción de cifras publicadas para curvas (fila 4 de docs/oficina/cobertura.md, bootstrap()).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021),
// cap. 7, Table 7.3 «OIS Rates and the calculation of the OIS zero curve», p. 176. La curva es lineal
// en tasa cero continua entre vencimientos; los ceros a 2 y 5 años hacen que valgan par los bonos con
// cupón trimestral de 3 % y 4 %.
// Tolerancia 5e-7 en todas las comparaciones: media unidad del último dígito impreso (la tabla publica
// las tasas cero en porcentaje con 4 decimales, es decir 6 decimales en tanto por uno).
#include <gtest/gtest.h>
#include <qf/termstructure/bootstrap.hpp>
#include <cmath>

using qf::math::InterpolationMethod;
using qf::termstructure::BootstrapInstrument;
using qf::termstructure::bootstrap;

namespace {
    constexpr double kTol = 5e-7;

    // Tasa R compuesta m veces al año, expresada como tasa continua.
    double continua(double R, double m) {
        return m * std::log1p(R / m);
    }
}

// Hull 2021, cap. 7, Table 7.3, p. 176: tasas OIS a 1, 3, 6 y 12 meses (un solo pago).
TEST(ReproduccionCurvas, Hull2021Tabla7_3TasasCortas) {
    EXPECT_NEAR(continua(0.018, 12.0), 0.017987, kTol);
    EXPECT_NEAR(continua(0.020, 4.0), 0.019950, kTol);
    EXPECT_NEAR(continua(0.022, 2.0), 0.021880, kTol);
    EXPECT_NEAR(continua(0.025, 1.0), 0.024693, kTol);
}

// Hull 2021, cap. 7, Table 7.3, p. 176: tasas cero a 2 y 5 años, con las cortas sin redondear.
TEST(ReproduccionCurvas, Hull2021Tabla7_3TasasCeroDeSwaps) {
    const auto curve = bootstrap({
        {1.0 / 12.0, continua(0.018, 12.0), BootstrapInstrument::Deposit, 0.0},
        {0.25,       continua(0.020, 4.0),  BootstrapInstrument::Deposit, 0.0},
        {0.5,        continua(0.022, 2.0),  BootstrapInstrument::Deposit, 0.0},
        {1.0,        continua(0.025, 1.0),  BootstrapInstrument::Deposit, 0.0},
        {2.0,        0.03,                  BootstrapInstrument::Swap,    4.0},
        {5.0,        0.04,                  BootstrapInstrument::Swap,    4.0},
    }, InterpolationMethod::Linear);

    EXPECT_NEAR(curve.zeroRate(2.0), 0.029994, kTol);
    EXPECT_NEAR(curve.zeroRate(5.0), 0.040401, kTol);
}
