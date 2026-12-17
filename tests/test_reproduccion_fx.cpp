// Reproducción de cifras publicadas para FX (filas 20 y 22 de docs/oficina/cobertura.md).
// Fuentes: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021);
// wystup2017, Wystup, FX Options and Structured Products, 2.ª ed. (Wiley, 2017).
// Hull usa tasas continuas; YieldCurve guarda tasas cero continuas, así que se montan curvas planas
// con esas tasas. Con maturityDays = 365 * k, T = k años exactos.
#include <gtest/gtest.h>
#include <qf/instruments/fx_forward.hpp>
#include <qf/instruments/fx_option.hpp>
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

    // Entorno de las Tablas 1.4 y 1.5 de Wystup 2017: S = 0.9090 USD por EUR, sigma = 12 %,
    // rd (USD) = 3.57 %, rf (EUR) = 3.96 %. Las tablas no declaran la convención de tasas; la
    // inferida, igual para las dos, es depósito simple ACT/360 a 365 días:
    // DF = 1 / (1 + r * 365/360), es decir, tasa cero continua ln(1 + r * 365/360) con T = 1.
    MarketEnvironment makeEnvWystup() {
        const auto continua = [](double r) { return std::log1p(r * 365.0 / 360.0); };
        MarketEnvironment env = makeEnv(0.9090, continua(0.0357), continua(0.0396));
        env.setVolatility("PAR", 0.12);
        return env;
    }

    double deltaCrudaWystup(double strike) {
        const FxOption call(1.0, strike, 365, OptionType::Call, FxSide::Buy, "PAR", "DOM", "FOR");
        return call.greeks(makeEnvWystup()).delta;
    }
}

// Wystup 2017, cap. 1, Tabla 1.4, p. 19: call EUR / put USD a 1 año, K = 0.9090.
// Delta cruda 49.15 % EUR. Convención de delta: spot, sin ajuste por prima (prima pagada en USD),
// phi e^{-rf tau} N(phi d+) (ec. 16, p. 8; "raw spot delta", p. 17). Tasas: ver makeEnvWystup.
// Tolerancia 5e-5: el libro publica centésimas de punto porcentual.
TEST(ReproduccionFx, Wystup2017Tabla1_4DeltaCruda) {
    EXPECT_NEAR(deltaCrudaWystup(0.9090), 0.4915, 5e-5);
}

// Wystup 2017, cap. 1, Tabla 1.5, p. 20: misma opción y mercado con K = 0.7000. Delta cruda
// 94.82 % EUR. Misma convención de delta y de tasas que la Tabla 1.4.
TEST(ReproduccionFx, Wystup2017Tabla1_5DeltaCruda) {
    EXPECT_NEAR(deltaCrudaWystup(0.7000), 0.9482, 5e-5);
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
// -0.0677, -0.0629, +1.0934. La institución recibe yenes y paga dólares: compra yenes (Buy) con
// strike = dólares pagados / yenes recibidos. Tolerancia 5e-5: el libro publica 4 decimales.
// No se compara el total impreso, 0.9629: no reproduce ni la suma de los flujos publicados (0.9628)
// ni el Ejemplo 7.3 (1252.01/110 - 10.4191 = 0.96281, hull2021.txt:9941).
TEST(ReproduccionFx, Hull2021Ejemplo7_2ValorDeCadaForward) {
    const MarketEnvironment env = makeEnv(1.0 / 110.0, 0.025, 0.015);
    const double yen[3]    = {36.0, 36.0, 1236.0};
    const double dolar[3]  = {0.4, 0.4, 10.4};
    const double valor[3]  = {-0.0677, -0.0629, 1.0934};
    for (int k = 1; k <= 3; ++k) {
        const FxForward fwd(yen[k - 1], dolar[k - 1] / yen[k - 1], 365 * k, FxSide::Buy,
                            "PAR", "DOM", "FOR");
        EXPECT_NEAR(fwd.npv(env), valor[k - 1], 5e-5) << "k=" << k;
    }
}
