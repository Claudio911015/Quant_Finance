// Reproducción de cifras publicadas para FX (filas 20 y 21 de docs/oficina/cobertura.md).
// Fuentes: wystup2017, Wystup, FX Options and Structured Products, 2.ª ed. (Wiley, 2017), y
// hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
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

// Hull 2021, cap. 17, sección 17.5, Ejemplo 17.2, pp. 394-395: call europea a 4 meses sobre la libra,
// S0 = 1.6000, K = 1.6000, r = 8 % (USD), rf = 11 % (GBP), tasas continuas (ec. 17.11). Volatilidad
// 20 % da 0.0639 y 10 % da 0.0285. Tolerancia 5e-5: el libro publica 4 decimales.
// Equivalencia de plazo: T = 4/12 no es un número entero de días; se usa maturityDays = 122
// (T_c = 122/365). El precio de Garman-Kohlhagen depende de T solo por DF_d, DF_f y sigma^2 T
// (ec. 17.13 con F0 = S0 DF_f / DF_d), así que con tasas r * 365/366 (DF = e^{-r/3}) y volatilidad
// sigma * sqrt(365/366) (sigma^2 T_c = sigma^2 / 3) el entorno es exactamente equivalente a T = 1/3.
namespace {
    double precioHull17_2(double vol) {
        MarketEnvironment env = makeEnv(1.6, 0.08 * 365.0 / 366.0, 0.11 * 365.0 / 366.0);
        env.setVolatility("PAR", vol * std::sqrt(365.0 / 366.0));
        const FxOption call(1.0, 1.6, 122, OptionType::Call, FxSide::Buy, "PAR", "DOM", "FOR");
        return call.npv(env);
    }
}

TEST(ReproduccionFx, Hull2021Ejemplo17_2Volatilidad20) {
    EXPECT_NEAR(precioHull17_2(0.20), 0.0639, 5e-5);
}

TEST(ReproduccionFx, Hull2021Ejemplo17_2Volatilidad10) {
    EXPECT_NEAR(precioHull17_2(0.10), 0.0285, 5e-5);
}

// Wystup 2017, cap. 1, Tabla 1.4, p. 19 (K = 0.9090) y Tabla 1.5, p. 20 (K = 0.7000): call EUR / put
// USD a 1 año, S = 0.9090 USD por EUR, sigma = 12 %, rf (EUR) = 3.96 %, rd (USD) = 3.57 %. Valor en
// % EUR = npv / S con nocional 1 EUR. Convención INFERIDA (las tablas no la declaran): depósitos
// simples ACT/360 a 365 días, DF = 1 / (1 + r * 365/360), la misma para las dos tablas.
// Tolerancias 5e-6 (4.427 %) y 5e-5 (21.88 %).
namespace {
    double valorWystupEnEur(double strike) {
        const double spot = 0.9090;
        MarketEnvironment env = makeEnv(spot, std::log(1.0 + 0.0357 * 365.0 / 360.0),
                                        std::log(1.0 + 0.0396 * 365.0 / 360.0));
        env.setVolatility("PAR", 0.12);
        const FxOption call(1.0, strike, 365, OptionType::Call, FxSide::Buy, "PAR", "DOM", "FOR");
        return call.npv(env) / spot;
    }
}

TEST(ReproduccionFx, Wystup2017Tabla1_4Valor) {
    EXPECT_NEAR(valorWystupEnEur(0.9090), 0.04427, 5e-6);
}

TEST(ReproduccionFx, Wystup2017Tabla1_5Valor) {
    EXPECT_NEAR(valorWystupEnEur(0.7000), 0.2188, 5e-5);
}
