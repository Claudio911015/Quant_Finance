// Reproducción de cifras publicadas para la curva de crédito (fila 15 de docs/oficina/cobertura.md).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
// La fuente primaria de la fila (okane2008) no está en la biblioteca local; Hull es la segunda fuente.
// No se reproducen las Tablas 25.2-25.4 (valor de un CDS): Hull paga primas anuales con incumplimiento a
// mitad de año, y cdsValue usa pagos trimestrales con conteo de días, así que no es la misma convención.
#include <gtest/gtest.h>
#include <qf/xva/credit_curve.hpp>
#include <qf/xva/piecewise_hazard_curve.hpp>
#include <cmath>
#include <vector>

using qf::xva::FlatHazardRate;
using qf::xva::PiecewiseHazardCurve;

// Hull 2021, cap. 24, Ejemplo 24.1, p. 565: con R = 40 % y spreads de 150, 180 y 195 pb, las tasas de
// riesgo promedio (ec. 24.2) son 2.5 %, 3.0 % y 3.25 %; las de cada año son 2.5 %, 3.5 % y 3.75 %.
// Tolerancia 1e-12: las cifras son exactas (aritmética de tres cifras), no redondeos de una tabla.
TEST(ReproduccionCredito, Hull2021Ejemplo24_1HazardPorTramos) {
    const double R = 0.40;
    // ec. (24.2): λ = s / (1 − R), con la tasa plana del código para el primer año.
    FlatHazardRate flat1(0.0150 / (1.0 - R));
    EXPECT_NEAR(flat1.hazardRate(), 0.025, 1e-12);

    PiecewiseHazardCurve curve({1.0, 2.0, 3.0}, {0.025, 0.035, 0.0375});
    const double avg[3] = {0.025, 0.030, 0.0325};
    for (int i = 0; i < 3; ++i) {
        const double t = i + 1.0;
        // Tasa promedio λ̄(t) = −ln V(t) / t (ec. 24.1).
        EXPECT_NEAR(-std::log(curve.survivalProbability(t)) / t, avg[i], 1e-12) << "t=" << t;
        EXPECT_NEAR(1.0 - curve.survivalProbability(t), 1.0 - std::exp(-avg[i] * t), 1e-12);
    }
    EXPECT_NEAR(curve.hazardRate(2.5), 0.0375, 1e-12);
}

// Hull 2021, cap. 25, Tabla 25.1, p. 592: λ = 2 % anual; supervivencia a fin de año 0.9802, 0.9608,
// 0.9418, 0.9231, 0.9048 y probabilidad de incumplimiento en el año 0.0198, 0.0194, 0.0190, 0.0186, 0.0183.
// Tolerancia 5e-5: la tabla publica 4 decimales.
TEST(ReproduccionCredito, Hull2021Tabla25_1SupervivenciaEIncumplimiento) {
    FlatHazardRate curve(0.02);
    const double surv[5] = {0.9802, 0.9608, 0.9418, 0.9231, 0.9048};
    const double dflt[5] = {0.0198, 0.0194, 0.0190, 0.0186, 0.0183};
    double prev = 1.0;
    for (int k = 1; k <= 5; ++k) {
        const double s = curve.survivalProbability(k);
        EXPECT_NEAR(s, surv[k - 1], 5e-5) << "año " << k;
        EXPECT_NEAR(prev - s, dflt[k - 1], 5e-5) << "año " << k;
        prev = s;
    }
}
