// Reproducción de cifras publicadas para los modelos de tasa corta (docs/oficina/cobertura.md).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
// La fuente primaria de la fila 10a (hull1990) no aporta aquí la cifra; Hull 2021 es la segunda fuente.
#include <gtest/gtest.h>
#include <qf/instruments/capfloor.hpp>
#include <qf/termstructure/yieldcurve.hpp>
#include <vector>

using qf::instruments::CapFloor;
using qf::instruments::CapFloorType;
using qf::math::InterpolationMethod;
using qf::termstructure::YieldCurve;

// Hull 2021, cap. 32, Example 32.1 y Table 32.2, p. 748, y Table 32.3, p. 749: put europeo a 3 años
// (3*365 días) sobre un cupón cero que paga 100 en 9 años, strike 63, Hull-White con a = 0.1 y
// sigma = 0.01. La columna Analytic publica 1.8093.
//
// Equivalencia caplet-put (cap. 29, ec. 29.6, p. 694): un caplet de principal L y tasa RK sobre un
// periodo d es un put con strike L sobre un bono de nominal L*(1 + RK*d). Aquí L = 63, d = 6 y
// L*(1 + RK*d) = 100. RK se DERIVA de esa igualdad; no es una cifra publicada.
//
// Curva: nodos de la Table 32.2 (tasas continuas, actual/365) con interpolación lineal, como Hull.
// Bastan cuatro: los días 1095 y 3285 caen entre 731 y 1096 y entre 2922 y 3287, y la interpolación
// lineal solo usa los nodos vecinos.
//
// Tolerancia 5e-5: media unidad del último dígito impreso (4 decimales).
TEST(ReproduccionTasasCortas, Hull2021Tabla32_3CapletHullWhite) {
    const YieldCurve curve({731.0 / 365.0, 1096.0 / 365.0, 2922.0 / 365.0, 3287.0 / 365.0},
                           {5.79733 / 100.0, 6.30595 / 100.0, 7.30852 / 100.0, 7.39790 / 100.0},
                           InterpolationMethod::Linear);

    const double principal = 63.0;
    const double accrual   = 6.0;
    const double rateK     = (100.0 / principal - 1.0) / accrual;

    const CapFloor caplet(CapFloorType::Cap, principal, rateK,
                          std::vector<double>{3.0, 9.0}, 0.1, 0.01);

    EXPECT_NEAR(caplet.price(curve), 1.8093, 5e-5);
}
