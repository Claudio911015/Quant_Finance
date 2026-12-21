"""Reproducción de cifras publicadas con los pricers FX del desk.

Hull 2021 (Options, Futures, and Other Derivatives), cap. 17, sección 17.5, Ejemplo 17.2, pp. 394-395:
call europea a 4 meses sobre la libra, S0 = K = 1.6000, r = 8 % (EE. UU.), rf = 11 % (Gran Bretaña),
tasas continuas, T = 0.3333. El libro publica 0.0639 con volatilidad de 20 % y 0.0285 con 10 %.

Las etiquetas del pricer son fijas: aquí USDMXN representa GBP/USD, TIIE-F la curva doméstica (USD),
SOFR la extranjera (GBP) y "MXN"/"notional_usd" son dólares y libras respectivamente.

Plazo: el pricer toma días enteros y T = días/365, así que se usa days=122 con un entorno equivalente.
Garman-Kohlhagen depende de T solo por DF_d, DF_f y sigma^2 T. Con tasas r*365/366 y rf*365/366,
DF = exp(-r/3) y exp(-rf/3); con volatilidad sigma*sqrt(365/366), la varianza total es sigma^2/3.
"""
import math
from datetime import date

from desk.api.market import MarketContext
from desk.api.pricing import PRODUCTS
from desk.api.qf import qfpy

AJUSTE = 365.0 / 366.0


def contexto_plano(spot, r_dom, r_for, vol):
    """MarketContext con curvas y superficie planas (tasas continuas)."""
    curvas = {
        nombre: qfpy.YieldCurve([0.25, 5.0], [r, r], qfpy.InterpolationMethod.Linear)
        for nombre, r in (("TIIE-F", r_dom), ("SOFR", r_for))
    }
    superficie = qfpy.VolSurface([0.25, 5.0], [1.0, 2.0], [[vol, vol], [vol, vol]])
    return MarketContext("plano", date(2026, 1, 1), curvas, {}, spot, superficie, {}, {})


def _precio_ejemplo_17_2(vol):
    ctx = contexto_plano(1.6, 0.08 * AJUSTE, 0.11 * AJUSTE, vol * math.sqrt(AJUSTE))
    producto = PRODUCTS["fx_option"]
    params = producto.validate(
        {"option_type": "call", "side": "buy", "notional_usd": 1.0, "strike": 1.6, "days": 122}
    )
    return producto.price(params, ctx)["pv"]


# Tolerancia 5e-5: el libro publica 4 decimales.


def test_hull2021_ejemplo_17_2_vol_20():
    """Hull 2021, cap. 17, Ejemplo 17.2, pp. 394-395: volatilidad 20 %, precio 0.0639."""
    pv = _precio_ejemplo_17_2(0.20)
    print("Hull 2021 Ej. 17.2 vol 20 %%: pv=%.8f publicado=0.0639" % pv)
    assert abs(pv - 0.0639) <= 5e-5


def test_hull2021_ejemplo_17_2_vol_10():
    """Hull 2021, cap. 17, Ejemplo 17.2, pp. 394-395: volatilidad 10 %, precio 0.0285."""
    pv = _precio_ejemplo_17_2(0.10)
    print("Hull 2021 Ej. 17.2 vol 10 %%: pv=%.8f publicado=0.0285" % pv)
    assert abs(pv - 0.0285) <= 5e-5
