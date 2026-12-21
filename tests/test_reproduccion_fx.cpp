// Reproducción de cifras publicadas para FX (filas 20 y 24 de docs/oficina/cobertura.md).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
// Hull usa tasas continuas; YieldCurve guarda tasas cero continuas, así que se montan curvas planas
// con esas tasas. Con maturityDays = 365 * k, T = k años exactos.
#include <gtest/gtest.h>
#include <qf/instruments/fx_forward.hpp>
#include <qf/core/market_environment.hpp>
#include <qf/models/heston_calibrator.hpp>
#include <qf/pricingengines/blackscholes.hpp>
#include <qf/termstructure/volsurface.hpp>
#include <cmath>
#include <vector>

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

    // Vol implícita que VolSurface::fromQuotes asigna a la prima de un call sobre la libra con
    // S0 = K = 1.6, r = 0.08, rf = 0.11 y T = 1/3 años (4 meses; el libro redondea a 0.3333).
    // fromQuotes exige una rejilla rectangular de al menos 2x2 y el ejemplo da una sola prima:
    // las otras tres celdas son relleno, calls a vol plana 0.20 (no son cifras publicadas).
    // Cada celda se invierte por separado, así que el relleno no influye en la devuelta.
    double volDesdePrimaHull17_2(double prima) {
        const double spot = 1.6, r = 0.08, rf = 0.11;
        const auto call = OptionType::Call;
        std::vector<qf::models::OptionQuote> quotes;
        for (double t : {1.0 / 3.0, 2.0 / 3.0}) {
            for (double k : {1.6, 1.7}) {
                const bool publicada = t < 0.5 && k < 1.65;
                const double precio = publicada ? prima
                    : qf::pricingengines::blackScholes(
                          {spot, k, r, rf, 0.20, t, call, ExerciseType::European}).price;
                quotes.push_back({k, t, call, precio});
            }
        }
        return qf::termstructure::VolSurface::fromQuotes(spot, r, rf, quotes).vols()[0][0];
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

// Hull 2021, cap. 17, Ejemplo 17.2, pp. 394-395: un call a 4 meses con prima 0.043 tiene vol implícita
// 14.1 %. Tolerancia 5e-4: el libro publica la vol en % con un decimal. Relleno de la rejilla: ver
// volDesdePrimaHull17_2.
TEST(ReproduccionFx, Hull2021Ejemplo17_2VolImplicitaDesdePrima) {
    EXPECT_NEAR(volDesdePrimaHull17_2(0.043), 0.141, 5e-4);
}

// Hull 2021, cap. 17, Ejemplo 17.2, pp. 394-395: los precios publicados 0.0639 (vol 20 %) y 0.0285
// (vol 10 %), invertidos. Tolerancia 1.5e-4: la prima tiene 4 decimales (error de hasta 5e-5) y la
// vega es ~0.355 al 20 % y ~0.352 al 10 %, así que el redondeo equivale a unos 1.4e-4 de vol.
// Relleno de la rejilla: ver volDesdePrimaHull17_2.
TEST(ReproduccionFx, Hull2021Ejemplo17_2InversionDePreciosPublicados) {
    EXPECT_NEAR(volDesdePrimaHull17_2(0.0639), 0.20, 1.5e-4);
    EXPECT_NEAR(volDesdePrimaHull17_2(0.0285), 0.10, 1.5e-4);
}
