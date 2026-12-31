// Reproducción de cifras publicadas para curvas (filas 5 y 6 de docs/oficina/cobertura.md).
// Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global (Pearson, 2021).
#include <gtest/gtest.h>
#include <qf/termstructure/ois_bootstrap.hpp>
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
    const YieldCurve proj({0.5, 1.0, 2.0, 3.0, 5.0}, {0.03, 0.03, 0.03, 0.03, 0.03});
    const double forward[3] = {0.009182, 0.009275, 0.009368};
    std::vector<FxForwardQuote> q;
    for (int k = 1; k <= 3; ++k) q.push_back({365 * k, 1.0 / forward[k - 1] - 110.0});

    const YieldCurve jpy = bootstrapXccyDiscount(q, {}, 110.0, usd, proj);
    for (int k = 1; k <= 3; ++k)
        EXPECT_NEAR(jpy.discountFactor(static_cast<double>(k)), std::exp(-0.015 * k), 6e-5) << "k=" << k;
}

// Hull 2021, cap. 7, Table 7.3 «OIS Rates and the calculation of the OIS zero curve», p. 176: tasas cero
// continuas a 1, 3, 6 y 12 meses y a 2 y 5 años, con la curva cero lineal entre vencimientos y los OIS a
// 2 y 5 años como bonos a la par con cupón trimestral. Los periodos de devengo son fracciones exactas de
// año (apéndice de DerivaGem, p. 853).
// Unidad de tiempo: bootstrapOis cuenta en días enteros con t = días/365, y un trimestre (91.25 días) no es
// entero. Aquí 365 «días» = 1 mes: las tasas van por mes (anual/12), periodDays = 1095 es un trimestre
// exacto y la cero anual es 12 por la que devuelve la curva. Es un cambio de unidad exacto: R*tau y z*t no
// cambian y la interpolación lineal es invariante a la escala. Las cuatro tasas cortas componen a su propio
// plazo, así que son tasas simples (Deposit).
// Tolerancia 5e-7: media unidad del último dígito publicado (4 decimales en porcentaje).
TEST(ReproduccionCurvas, Hull2021Tabla7_3BootstrapOis) {
    const std::vector<OisQuote> quotes = {
        {365, 0.018 / 12, OisQuote::Deposit},  {1095, 0.020 / 12, OisQuote::Deposit},
        {2190, 0.022 / 12, OisQuote::Deposit}, {4380, 0.025 / 12, OisQuote::Deposit},
        {8760, 0.030 / 12, OisQuote::Ois},     {21900, 0.040 / 12, OisQuote::Ois}};
    const YieldCurve curve = bootstrapOis(quotes, 1095, qf::math::DayCountConvention::ACT_365,
                                          qf::math::InterpolationMethod::Linear);

    const int months[6] = {1, 3, 6, 12, 24, 60};
    const double zero[6] = {0.017987, 0.019950, 0.021880, 0.024693, 0.029994, 0.040401};
    for (int i = 0; i < 6; ++i)
        EXPECT_NEAR(12.0 * curve.zeroRate(months[i]), zero[i], 5e-7) << "meses=" << months[i];
}
