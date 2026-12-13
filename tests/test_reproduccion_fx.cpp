// Reproducción de cifras publicadas para FX (fila 20 de docs/oficina/cobertura.md).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
// Hull usa tasas continuas; YieldCurve guarda tasas cero continuas, así que se montan curvas planas
// con esas tasas. Con maturityDays = 365 * k, T = k años exactos.
#include <gtest/gtest.h>
#include <qf/instruments/fx_forward.hpp>
#include <qf/core/market_environment.hpp>
#include <cmath>

using namespace qf::instruments;
using qf::core::MarketEnvironment;
using qf::termstructure::YieldCurve;

namespace {
    YieldCurve flat(double r) {
        return YieldCurve({0.5, 1.0, 2.0, 3.0, 5.0}, {r, r, r, r, r});
    }

    MarketEnvironment makeEnv(double spot, double rDom, double rFor) {
        MarketEnvironment env;
        env.addCurve("DOM", flat(rDom));
        env.addCurve("FOR", flat(rFor));
        env.setSpot("PAR", spot);
        return env;
    }
}

// Hull 2021, cap. 5, Ejemplo 5.6, p. 139: tasas a 2 años de 3 % (AUD) y 1 % (USD), spot 0.7500 USD/AUD,
// forward 0.7500 e^{(0.01-0.03)*2} = 0.7206. Tolerancia 5e-5: el libro publica 4 decimales.
TEST(ReproduccionFx, Hull2021Ejemplo5_6ForwardRate) {
    const MarketEnvironment env = makeEnv(0.7500, 0.01, 0.03);
    const FxForward fwd(1000.0, 0.7000, 730, FxSide::Buy, "PAR", "DOM", "FOR");
    EXPECT_NEAR(fwd.forwardRate(env), 0.7206, 5e-5);
}

// Hull 2021, cap. 5, Ejemplo 5.6, p. 139: con forward pactado a 0.7000 por 1,061.84 AUD, la ganancia
// sin riesgo es 765.15 - 743.29 = 21.87 USD en 2 años. Es el valor del forward (comprador de AUD)
// capitalizado a la tasa USD: npv * e^{0.01*2}. Tolerancia 0.01 USD: el libro publica centavos
// (y sus dos términos están redondeados a centavos, hasta 0.01 de diferencia en la resta).
TEST(ReproduccionFx, Hull2021Ejemplo5_6ValorDelForwardPactado) {
    const MarketEnvironment env = makeEnv(0.7500, 0.01, 0.03);
    const FxForward fwd(1061.84, 0.7000, 730, FxSide::Buy, "PAR", "DOM", "FOR");
    EXPECT_NEAR(fwd.npv(env) * std::exp(0.01 * 2.0), 21.87, 0.01);
}

// Hull 2021, cap. 7, Ejemplo 7.2, p. 190 (swap de divisas valuado como forwards): r = 2.5 % USD,
// rf = 1.5 % JPY, spot 1/110 USD por JPY. Tipos forward a 1, 2 y 3 años: 0.009182, 0.009275, 0.009368.
// Tolerancia 5e-7: el libro publica 6 decimales.
TEST(ReproduccionFx, Hull2021Ejemplo7_2TiposForward) {
    const MarketEnvironment env = makeEnv(1.0 / 110.0, 0.025, 0.015);
    const double esperado[3] = {0.009182, 0.009275, 0.009368};
    for (int k = 1; k <= 3; ++k) {
        const FxForward fwd(1.0, 0.01, 365 * k, FxSide::Buy, "PAR", "DOM", "FOR");
        EXPECT_NEAR(fwd.forwardRate(env), esperado[k - 1], 5e-7) << "k=" << k;
    }
}

// Hull 2021, cap. 7, Ejemplo 7.2, p. 190: valor presente de cada forward del swap (millones de USD):
// -0.0677, -0.0629, +1.0934; total +0.9629. La institución recibe yenes y paga dólares: compra yenes
// (Buy) con strike = dólares pagados / yenes recibidos. Tolerancia por flujo 5e-5: el libro publica
// 4 decimales. Tolerancia del total 1.7e-4: los flujos salen con spot 1/110, pero el total publicado
// corresponde al spot redondeado 0.009091 que imprime el libro; ese redondeo (1e-5 relativo sobre
// una pata en yenes de 11.38) mueve el total 1.15e-4, más los 5e-5 de los 4 decimales.
TEST(ReproduccionFx, Hull2021Ejemplo7_2ValorDeCadaForward) {
    const MarketEnvironment env = makeEnv(1.0 / 110.0, 0.025, 0.015);
    const double yen[3]    = {36.0, 36.0, 1236.0};
    const double dolar[3]  = {0.4, 0.4, 10.4};
    const double valor[3]  = {-0.0677, -0.0629, 1.0934};
    double total = 0.0;
    for (int k = 1; k <= 3; ++k) {
        const FxForward fwd(yen[k - 1], dolar[k - 1] / yen[k - 1], 365 * k, FxSide::Buy,
                            "PAR", "DOM", "FOR");
        const double v = fwd.npv(env);
        EXPECT_NEAR(v, valor[k - 1], 5e-5) << "k=" << k;
        total += v;
    }
    EXPECT_NEAR(total, 0.9629, 1.7e-4);
}
