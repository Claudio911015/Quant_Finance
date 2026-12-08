# Matriz de cobertura de QF Desk

> **Estado al 2026-12-08.** Inventario de tasas (T-0011). Criterio de cada columna:
> - **Modelo**: elemento de C++ que existe en `include/` y `src/`.
> - **Referencia**: clave de `docs/tex/referencias.bib` con autor y año, tomada de lo que el repo cita para ese método en los capítulos 02, 03, 05 o 07; `falta` si el repo no cita nada para el método.
> - **Implementado**: `sí` si hay código C++ en `include/` o `src/`.
> - **Pruebas**: `sí` si algún `TEST` de `tests/*.cpp` llama a la clase o función. Las pruebas de Python no cuentan.
> - **Reproducción**: `sí` solo si un script de `docs/tex/verificacion/` o una tabla del capítulo compara contra una cifra publicada en la obra citada. La validación contra QuantLib, la paridad o Monte Carlo contra fórmula analítica no cuentan.
> - **Documentado**: `sí` solo si una sección de `docs/tex/capitulos/` trata el método y cita la misma clave de Referencia.
> - **Aprobado**: siempre `no` hasta la revisión de la oficina.

| Modelo | Referencia | Implementado | Pruebas | Reproducción | Documentado | Aprobado |
|---|---|---|---|---|---|---|
| 1. Curva cero, interpolación lineal (`Interpolator`, `Linear`) | hagan2006, Hagan y West 2006 | sí | sí | no | sí | no |
| 2. Curva cero, spline cúbico (`Interpolator`, `CubicSpline`) | hagan2006, Hagan y West 2006 | sí | sí | no | sí | no |
| 3. Curva cero, log-lineal (`Interpolator`, `LogLinear`) | hagan2006, Hagan y West 2006 | sí | sí | no | sí | no |
| 4. Bootstrap de curva (`bootstrap`) | falta | sí | sí | no | no | no |
| 5. Bootstrap OIS (`bootstrapOis`) | ametrano2013, Ametrano y Bianchetti 2013 | sí | sí | no | sí | no |
| 6. Bootstrap de descuento cross-currency (`bootstrapXccyDiscount`) | fujii2009, Fujii, Shimada y Takahashi 2009 | sí | sí | no | sí | no |
| 7. Swap de tasa fija contra flotante (`InterestRateSwap`) | brigo2006, Brigo y Mercurio 2006 | sí | sí | no | no | no |
| 8. Swap OIS (`OisSwap`) | brigo2006, Brigo y Mercurio 2006 | sí | sí | no | no | no |
| 9. Swap cross-currency (`XccySwap`) | hull2018, Hull 2018 | sí | sí | no | no | no |
| 10a. Cap/floor, Hull-White analítico (`CapFloor::price`) | hull1990, Hull y White 1990 | sí | sí | no | sí | no |
| 10b. Cap/floor, curva dual (`CapFloor::priceDualCurve`) | falta | sí | sí | no | no | no |
| 11. Swaption (`Swaption::price`; `priceDualCurve` incluido) | jamshidian1989, Jamshidian 1989 | sí | sí | no | sí | no |

## Evidencia

- Fila 1 (curva cero, lineal). Clase: `include/qf/math/interpolation.hpp` `Interpolator` (con `YieldCurve`, `include/qf/termstructure/yieldcurve.hpp`). Prueba: `tests/test_math.cpp` `Interpolation.LinearExactAtKnots`. Sección: `cap02_curvas.tex:55` (Representación e interpolación de una curva). Cifra de referencia: no está en el repo (falta el ejemplo numérico de Hagan y West 2006 con tasas forward por método).
- Fila 2 (curva cero, spline cúbico). Clase: `include/qf/math/interpolation.hpp` `Interpolator` (con `YieldCurve`, `include/qf/termstructure/yieldcurve.hpp`; es el método por defecto de `YieldCurve`). Prueba: `tests/test_math.cpp` `Interpolation.CubicSplineExactAtKnots`. Sección: `cap02_curvas.tex:99` (Representación e interpolación de una curva). Cifra de referencia: no está en el repo (falta el ejemplo numérico de Hagan y West 2006 con spline sobre una curva de pilares).
- Fila 3 (curva cero, log-lineal). Clase: `include/qf/math/interpolation.hpp` `Interpolator` (`LogLinear`). Prueba: `tests/test_math.cpp` `Interpolation.LogLinearExactAtKnots`. Sección: `cap02_curvas.tex:55` (Representación e interpolación de una curva; el backend no lo usa, `cap02_curvas.tex:73`). Cifra de referencia: no está en el repo (falta el ejemplo numérico de Hagan y West 2006 con interpolación log-lineal sobre tasas cero).
- Fila 4 (bootstrap de curva). Clase: `include/qf/termstructure/bootstrap.hpp` `bootstrap()`. Prueba: `tests/test_termstructure.cpp` `Bootstrap.SwapParRatesRecovered`. Sección: `cap02_curvas.tex:372` (Validación; el capítulo dice que el bootstrap en sí no se contrasta, `cap02_curvas.tex:404`). Cifra de referencia: no está en el repo (falta la obra de referencia: el repo no cita ninguna para el bootstrap genérico de tasas par).
- Fila 5 (bootstrap OIS). Clase: `include/qf/termstructure/ois_bootstrap.hpp` `bootstrapOis()`. Prueba: `tests/test_ois_bootstrap.cpp` `OisBootstrap.EveryOisRepricesToItsQuote`. Sección: `cap02_curvas.tex:108` (Bootstrap de las curvas OIS; cita en `cap02_curvas.tex:173`). Cifra de referencia: no está en el repo (falta una curva OIS de ejemplo de Ametrano y Bianchetti 2013 con sus factores de descuento).
- Fila 6 (bootstrap de descuento cross-currency). Clase: `include/qf/termstructure/xccy_bootstrap.hpp` `bootstrapXccyDiscount()`. Prueba: `tests/test_xccy_bootstrap.cpp` `XccyBootstrap.EveryForwardRepricesToItsQuote`. Sección: `cap07_xccy.tex:112` (Curvas, base y colateral; cita en `cap07_xccy.tex:119`). Cifra de referencia: no está en el repo (falta una curva de base de ejemplo de Fujii, Shimada y Takahashi 2009).
- Fila 7 (swap de tasa fija contra flotante). Clase: `include/qf/instruments/swap.hpp` `InterestRateSwap`. Prueba: `tests/test_instruments.cpp` `Swap.ParRateGivesZeroNPV`. Sección: `cap03_swaps_ois.tex:121` (Valor presente, anualidad y tasa par; la cita de Brigo y Mercurio 2006 está solo en `cap03_swaps_ois.tex:474`, en Referencias). Cifra de referencia: no está en el repo (falta una tasa par o valor de swap de Brigo y Mercurio 2006 o Hull 2018).
- Fila 8 (swap OIS). Clase: `include/qf/instruments/ois_swap.hpp` `OisSwap`. Prueba: `tests/test_ois_swap.cpp` `OisSwap.NpvAtParRateIsZero`. Sección: `cap03_swaps_ois.tex:71` (Cupones fijo y flotante; la cita de Brigo y Mercurio 2006 está solo en `cap03_swaps_ois.tex:474`, en Referencias; `cap03_swaps_ois.tex:115` cita ISDA 2021 solo para lo que el código no implementa). Cifra de referencia: no está en el repo (falta un ejemplo numérico de capitalización compuesta de swap OIS en Brigo y Mercurio 2006).
- Fila 9 (swap cross-currency). Clase: `include/qf/instruments/xccy_swap.hpp` `XccySwap`. Prueba: `tests/test_xccy_swap.cpp` `XccySwap.ParSpreadMakesTheValueZero`. Sección: `cap07_xccy.tex:63` (Valor de cada pata y del swap; la cita de Hull 2018 está en `cap07_xccy.tex:306-310`, en Referencias). Cifra de referencia: no está en el repo (falta un ejemplo numérico de swap de divisas con intercambio de principales de Hull 2018).
- Fila 10a (cap/floor, Hull-White analítico). Clase: `include/qf/instruments/capfloor.hpp` `CapFloor::price`. Prueba: `tests/test_capfloor.cpp` `CapFloor.CapFloorParityFlatCurve` (compara la paridad cap-floor, no una cifra publicada). Sección: `cap05_hull_white.tex:127` (Cap y floor; cita en `cap05_hull_white.tex:187`). Cifra de referencia: no está en el repo (falta un precio de caplet o cap de Hull y White 1990 o Brigo y Mercurio 2006).
- Fila 10b (cap/floor, curva dual). Clase: `include/qf/instruments/capfloor.hpp` `CapFloor::priceDualCurve`. Prueba: `tests/test_capfloor.cpp` `CapFloorDual.IsTheSumOfCapletsTimesTheDiscountRatio` (compara contra la propia suma de caplets, no contra una cifra publicada). Sección: `cap05_hull_white.tex:127` (Cap y floor; el método se describe en `cap05_hull_white.tex:175-181` sin cita). Cifra de referencia: no está en el repo (falta una cifra de cap con curva de proyección distinta de la de descuento; cap05 no cita obra para este método, y el marco multicurva de `cap03_swaps_ois.tex:224` se atribuye a Ametrano y Bianchetti 2013 sin ligarlo a `priceDualCurve`).
- Fila 11 (swaption). Clase: `include/qf/instruments/swaption.hpp` `Swaption::price` (y `priceDualCurve`). Prueba: `tests/test_swaption.cpp` `Swaption.PayerReceiverParityFlatCurve` (compara paridad payer-receiver, no una cifra publicada). Sección: `cap05_hull_white.tex:191` (Swaption europea por Jamshidian; cita en `cap05_hull_white.tex:244`). Cifra de referencia: no está en el repo (falta un precio de swaption de Jamshidian 1989 para comparar).
