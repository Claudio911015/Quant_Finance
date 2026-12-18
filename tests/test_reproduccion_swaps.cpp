// Reproducción de cifras publicadas para swaps (fila 9 de docs/oficina/cobertura.md, XccySwap).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
//
// Ejemplo 7.3 (swap de divisas fijo contra fijo, valuado como diferencia de bonos): XccySwap es de
// tasa flotante contra flotante más spread; no tiene pata fija. Cada bono de Hull se obtiene como la
// pata "MXN" de una instancia: curva de proyección con tasa cero (DF = 1, cupón flotante = 0), de modo
// que el cupón es solo N * spread * tau, con spread = tasa fija y ACT/365 (tau = 1 con pagos cada 365
// días). Con ambos intercambios de principal, la pata "USD" (flotante proyectada y descontada en la
// misma curva) vale exactamente 0 por telescopía, y la pata "MXN" vale bono - N (el intercambio
// inicial a DF = 1); el test suma N de vuelta. Con fxRate = 1, N_M = N_U = N.
// Convención de Hull: cupones anuales, T = k años, tasas continuas planas. La clase solo admite la
// convención de diferencia de bonos, y aun así V = S0*B_F - B_D no se calcula en la clase: se arma en
// el test con los dos bonos. La convención de forwards del Ejemplo 7.2 (tipos forward realizados, total
// 0.9629) no existe en la clase; ambas convenciones coinciden por identidad.
#include <gtest/gtest.h>
#include <qf/instruments/xccy_swap.hpp>
#include <qf/core/market_environment.hpp>
#include <qf/math/daycount.hpp>

using namespace qf::instruments;
using qf::core::MarketEnvironment;
using qf::termstructure::YieldCurve;

namespace {
    YieldCurve flat(double r) {
        return YieldCurve({0.5, 1.0, 2.0, 3.0, 5.0}, {r, r, r, r, r});
    }

    // Instancia cuya pata "MXN" es un bono de cupón fijo `coupon` y principal `notional`;
    // la pata "USD" se anula (ver arriba).
    XccySwap bondSwap(double notional, double coupon) {
        return XccySwap(notional, 1.0, coupon, 0, {365, 730, 1095}, 1.0, 1.0, XccySide::PayUsd,
                        true, true, "NEUTRA", "CERO", "DESCUENTO", "PAR",
                        qf::math::DayCountConvention::ACT_365);
    }

    MarketEnvironment bondEnv(double rDisc) {
        MarketEnvironment env;
        env.addCurve("NEUTRA", flat(0.02));
        env.addCurve("CERO", flat(0.0));
        env.addCurve("DESCUENTO", flat(rDisc));
        env.setSpot("PAR", 1.0);
        return env;
    }

    // Valor del bono = npv de la instancia + principal (se quita el intercambio inicial).
    double bondValue(double notional, double coupon, double rDisc) {
        return bondSwap(notional, coupon).npv(bondEnv(rDisc)) + notional;
    }

    // VP de la pata "MXN" en un día de pago (cupón + intercambio final).
    double legPvAt(const XccySwap& s, const MarketEnvironment& env, int day) {
        double pv = 0.0;
        for (const XccyCashFlow& cf : s.cashFlows(env))
            if (cf.leg == "MXN" && cf.payDays == day) pv += cf.presentValue;
        return pv;
    }
}

// Hull 2021, cap. 7, Ejemplo 7.3, p. 191: bono en dólares (0.4, 0.4, 10.4; descuento 2.5 %), VP por
// flujo 0.3901, 0.3805, 9.6485. Tolerancia 5e-5 por flujo: el libro publica 4 decimales.
TEST(ReproduccionSwaps, Hull2021Ejemplo7_3FlujosDelBonoEnDolares) {
    const MarketEnvironment env = bondEnv(0.025);
    const XccySwap d = bondSwap(10.0, 0.04);
    EXPECT_NEAR(legPvAt(d, env, 365), 0.3901, 5e-5);
    EXPECT_NEAR(legPvAt(d, env, 730), 0.3805, 5e-5);
    EXPECT_NEAR(legPvAt(d, env, 1095), 9.6485, 5e-5);
}

// Hull 2021, cap. 7, Ejemplo 7.3, p. 191: bono en yenes (36, 36, 1,236; descuento 1.5 %), VP por flujo
// 35.46, 34.94, 1,181.61. Tolerancia 0.005: el libro publica 2 decimales.
TEST(ReproduccionSwaps, Hull2021Ejemplo7_3FlujosDelBonoEnYenes) {
    const MarketEnvironment env = bondEnv(0.015);
    const XccySwap y = bondSwap(1200.0, 0.03);
    EXPECT_NEAR(legPvAt(y, env, 365), 35.46, 0.005);
    EXPECT_NEAR(legPvAt(y, env, 730), 34.94, 0.005);
    EXPECT_NEAR(legPvAt(y, env, 1095), 1181.61, 0.005);
}

// Hull 2021, cap. 7, Ejemplo 7.3, p. 191: B_D = 10.4191 millones de dólares y B_F = 1,252.01 millones
// de yenes. Tolerancias: 5e-5 (4 decimales) y 0.005 (2 decimales).
TEST(ReproduccionSwaps, Hull2021Ejemplo7_3ValorDeLosBonos) {
    EXPECT_NEAR(bondValue(10.0, 0.04, 0.025), 10.4191, 5e-5);
    EXPECT_NEAR(bondValue(1200.0, 0.03, 0.015), 1252.01, 0.005);
}

// Hull 2021, cap. 7, Ejemplo 7.3, p. 192: V_swap = S0*B_F - B_D con S0 = 1/110 USD por JPY (recibe
// yenes, paga dólares). El libro imprime 0.9629 millones de dólares, pero con sus propios componentes
// publicados 1,252.01/110 - 10.4191 = 0.9628 (0.96281): el total impreso es una errata de redondeo de
// 1e-4 (la misma que el Ejemplo 7.2, que suma 0.9628 y no 0.9629). Por eso no se compara con 0.9629:
// se compara con la resta de los componentes publicados, con tolerancia 1e-4 (redondeo de B_F/110,
// 0.005/110 < 5e-5, y de B_D, 5e-5). El valor de la clase, 0.96279, difiere del 0.9629 impreso en 1.1e-4.
TEST(ReproduccionSwaps, Hull2021Ejemplo7_3ValorDelSwap) {
    const double bd = bondValue(10.0, 0.04, 0.025);
    const double bf = bondValue(1200.0, 0.03, 0.015);
    EXPECT_NEAR(bf / 110.0 - bd, 1252.01 / 110.0 - 10.4191, 1e-4);
}
