// Reproducción de cifras publicadas de crédito y XVA (filas 15, 17 y 18a de docs/oficina/cobertura.md).
//
// Fila 15 (curva de crédito). Fuente: hull2021, Hull, Options, Futures, and Other Derivatives, 11.ª ed. global
// (Pearson, 2021). La fuente primaria de la fila (okane2008) no está en la biblioteca local; Hull es la segunda.
//
// Filas 17 y 18a (CVA y DVA). Fuente: green2016, Andrew Green, XVA: Credit, Funding and Capital Valuation
// Adjustments (Wiley, 2016), cap. 3. La EPE de Green es la esperanza descontada E[exp(-∫r) V+] (ec. 3.13):
// corresponde a epeDisc.
// Tolerancia 0.05 (GBP): Green imprime las contribuciones a centavos y el CVA y el DVA tienen cada uno 10
// términos no nulos, así que la cota del redondeo acumulado, 10 x 0.005 = 0.05, vale para cada uno por
// separado. El BCVA suma 20 contribuciones (cota 20 x 0.005 = 0.10) y se le exige 0.05, más estricto.
// Los insumos son las columnas impresas de cada tabla.
#include <gtest/gtest.h>
#include <qf/xva/credit_curve.hpp>
#include <qf/xva/exposure_engine.hpp>
#include <qf/xva/piecewise_hazard_curve.hpp>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace qf::xva;

namespace {
    constexpr double LGD = 0.6;   // recuperación del 40 %
    constexpr double TOL = 0.05;  // ver cabecera (Green 2016)

    // Columnas de las Tables 3.1 (p. 44) y 3.3 (p. 51), t = 0, 0.5, ..., 5.5 años. Las casillas vacías son 0.
    // Las columnas comunes a las dos tablas (EPE y supervivencia de la contraparte) son iguales.
    const std::vector<double> EPE = {0,      701997, 877137, 914128, 880804, 816664,
                                     739458, 603905, 473606, 290466, 93556,  0};
    // Expected Negative Exposure de la Table 3.3, en valor absoluto.
    const std::vector<double> ENE = {0,       790189,  1138387, 1358724, 1485909, 1542157,
                                     1533924, 1378604, 1146750, 768355,  286472,  0};
    // Counterparty Survival Probability (CDS a 300 pb).
    const std::vector<double> SC = {1.0,     0.97530, 0.95046, 0.92713, 0.90362, 0.88108,
                                    0.85910, 0.83768, 0.81657, 0.79633, 0.77628, 0.75701};
    // Bank Survival Probability (CDS a 100 pb), Table 3.3.
    const std::vector<double> SB = {1.0,     0.99170, 0.98320, 0.97509, 0.96678, 0.95868,
                                    0.95064, 0.94267, 0.93469, 0.92690, 0.91905, 0.91140};

    // Curva por tramos que pasa por las supervivencias impresas: λ_i = ln(S_{i-1}/S_i)/0.5.
    PiecewiseHazardCurve curveFrom(const std::vector<double>& s) {
        std::vector<double> times, hazards;
        for (std::size_t i = 1; i < s.size(); ++i) {
            times.push_back(0.5 * static_cast<double>(i));
            hazards.push_back(std::log(s[i - 1] / s[i]) / 0.5);
        }
        return PiecewiseHazardCurve(times, hazards);
    }

    // Perfil armado a mano, con una sola trayectoria igual al perfil. De `days`, computeXva solo usa el tamaño;
    // las fechas salen de `times`.
    ExposureProfile profileFrom(const std::vector<double>& epe, const std::vector<double>& ene) {
        ExposureProfile p{};
        for (std::size_t i = 0; i < epe.size(); ++i) {
            p.times.push_back(0.5 * static_cast<double>(i));
            p.days.push_back(static_cast<int>(std::lround(p.times.back() * 365.0)));
        }
        p.epeDisc = p.pathDiscPos = epe;
        p.eneDisc = p.pathDiscNeg = ene;
        return p;
    }
}

// Hull 2021, cap. 24, Ejemplo 24.1, p. 565: con R = 40 % y spreads de 150, 180 y 195 pb, las tasas de
// riesgo promedio (ec. 24.2) son 2.5 %, 3.0 % y 3.25 %; las de cada año son 2.5 %, 3.5 % y 3.75 %.
// Tolerancia 1e-12: las cifras son exactas (aritmética de tres cifras), no redondeos de una tabla.
TEST(ReproduccionCredito, Hull2021Ejemplo24_1HazardPorTramos) {
    PiecewiseHazardCurve curve({1.0, 2.0, 3.0}, {0.025, 0.035, 0.0375});
    const double avg[3] = {0.025, 0.030, 0.0325};
    for (int i = 0; i < 3; ++i) {
        const double t = i + 1.0;
        EXPECT_NEAR(-std::log(curve.survivalProbability(t)) / t, avg[i], 1e-12) << "t=" << t;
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

// Green 2016, cap. 3, Table 3.1, p. 44: CVA unilateral de un swap de tasa en GBP a cinco años.
// CDS de la contraparte en 300 pb, recuperación del 40 %. Fila «Total»: 87,906.54.
TEST(ReproduccionCredito, Green2016Tabla3_1CvaUnilateral) {
    const ExposureProfile p = profileFrom(EPE, std::vector<double>(EPE.size(), 0.0));
    const XvaResult r = computeXva(p, curveFrom(SC), LGD, FlatHazardRate(0.0), LGD, 0.0);
    EXPECT_NEAR(r.cva, 87906.54, TOL);
}

// Green 2016, cap. 3, Table 3.3, p. 51: CVA y DVA bilaterales del mismo swap. Contraparte en 300 pb, banco en
// 100 pb, recuperaciones del 40 %. Fila «Total»: 84,745.66 y -49,054.34; fila «BCVA»: 35,691.32.
//
// En la tabla (ec. 3.47) cada término lleva la supervivencia de la otra parte en t_i. computeXva es unilateral
// (diferencia documentada en cap14), así que ese factor se mete en el perfil:
//   epeDisc_i = EPE_i * S_B(t_i)   y   eneDisc_i = |ENE_i| * S_C(t_i).
// El signo negativo del DVA es convención de Green; computeXva devuelve el DVA positivo y lo resta en `total`.
TEST(ReproduccionCredito, Green2016Tabla3_3CvaYDvaBilaterales) {
    std::vector<double> epe = EPE, ene = ENE;
    for (std::size_t i = 0; i < epe.size(); ++i) {
        epe[i] *= SB[i];
        ene[i] *= SC[i];
    }
    const XvaResult r = computeXva(profileFrom(epe, ene), curveFrom(SC), LGD, curveFrom(SB), LGD, 0.0);
    EXPECT_NEAR(r.cva, 84745.66, TOL);
    EXPECT_NEAR(r.dva, 49054.34, TOL);
    EXPECT_NEAR(r.total, 35691.32, TOL);
}
