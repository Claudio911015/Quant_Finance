// Reproducción de cifras publicadas para curvas (fila 6 de docs/oficina/cobertura.md).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
// Fujii, Shimada y Takahashi (fujii2010.txt) solo publica fórmulas, sin cifras; Lichters 2015, Tabla 4.1,
// publica spreads pero no factores de descuento. Se usa el ejemplo resuelto de Hull con forwards de divisas.
#include <gtest/gtest.h>
#include <qf/termstructure/xccy_bootstrap.hpp>
#include <qf/termstructure/yieldcurve.hpp>
#include <cmath>
#include <vector>

using namespace qf::termstructure;

// Hull 2021, cap. 7, Ejemplo 7.2, p. 190: r = 2.5 % USD, rf = 1.5 % JPY (continuas), spot 1/110 USD por JPY,
// tipos forward a 1, 2 y 3 años 0.009182, 0.009275, 0.009368 (USD por JPY). Se toma el yen como la divisa
// «MXN» de bootstrapXccyDiscount: spot 110 JPY/USD y puntos = 1/F_publicado - 110. Se espera recuperar la
// curva de descuento JPY, exp(-0.015 T). Tolerancia 6e-5 en el factor de descuento: el forward se publica
// con 6 decimales (error relativo máximo 5e-7/0.009182 = 5.4e-5, en el año 1) y DF = S*DFu*F, con DF ≈ 0.985.
TEST(ReproduccionCurvas, Hull2021Ejemplo7_2DescuentoImplicitoEnForwards) {
    const YieldCurve usd({0.5, 1.0, 2.0, 3.0, 5.0}, {0.025, 0.025, 0.025, 0.025, 0.025});
    const YieldCurve proj({0.5, 1.0, 2.0, 3.0, 5.0}, {0.015, 0.015, 0.015, 0.015, 0.015});
    const double forward[3] = {0.009182, 0.009275, 0.009368};
    std::vector<FxForwardQuote> q;
    for (int k = 1; k <= 3; ++k) q.push_back({365 * k, 1.0 / forward[k - 1] - 110.0});

    const YieldCurve jpy = bootstrapXccyDiscount(q, {}, 110.0, usd, proj);
    for (int k = 1; k <= 3; ++k)
        EXPECT_NEAR(jpy.discountFactor(static_cast<double>(k)), std::exp(-0.015 * k), 6e-5) << "k=" << k;
}
