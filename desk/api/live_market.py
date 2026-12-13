"""Construcción de `MKT-LIVE` a partir de MarketDataFeed (SOFR y Tesoro), FRED (USDMXN) y, si
están, las tasas swap SOFR publicadas que baja QuantSuite (`spikes/S3/cotizaciones.json`).

Solo se leen datos, se convierten cotizaciones con la fórmula del diseño, se miden desviaciones
estándar de series históricas y se arma el JSON del snapshot. La curva SOFR sale de las tasas
swap de QuantSuite (un pilar sin cotización se interpola linealmente en días entre sus vecinos);
sin ellas, o si son viejas, es una aproximación: rendimientos par del Tesoro en convención OIS,
sin spread de swap. Nada de pricing vive aquí.
"""
import copy
import json
import math
import re
import sqlite3
import statistics
from datetime import date
from typing import Any, Dict, List, Optional, Sequence, Tuple

from desk.api import marketdata, seed_market
from desk.api.errors import ApiError
from desk.api.market import LIVE_ID, _build_context

LIVE_LABEL = "Mercado vivo (SOFR aproximada)"
LIVE_LABEL_SWAPS = "Mercado vivo (SOFR de swaps publicados)"
# Cotizaciones swap con más días que esto respecto del Tesoro se ignoran (se vuelve a la aproximación).
SWAPS_MAX_AGE_DAYS = 10

# (etiqueta, días, tenor del Tesoro). `1D` viene de `sofr_rates`, no del Tesoro.
SOFR_PILLARS = (
    ("1D", 1, None),
    ("1M", 30, "1M"),
    ("3M", 91, "3M"),
    ("6M", 182, "6M"),
    ("1Y", 365, "1Y"),
    ("2Y", 730, "2Y"),
    ("3Y", 1095, "3Y"),
    ("5Y", 1825, "5Y"),
    ("7Y", 2555, "7Y"),
    ("10Y", 3650, "10Y"),
)


def treasury_to_ois(y: float, days: int) -> float:
    """Rendimiento par del Tesoro `y` (decimal) en la convención de las cotizaciones OIS.

    Plazos de hasta 1 año: `y × 360/365`; más largos: `((1 + y/2)² − 1) × 360/365`.
    """
    if days <= 365:
        return y * 360.0 / 365.0
    return ((1.0 + y / 2.0) ** 2 - 1.0) * 360.0 / 365.0


def tenor_days(tenor: str) -> int:
    """`1M` → 30, `6M` → 182, `5Y` → 1825 (los mismos días que `SOFR_PILLARS`)."""
    m = re.fullmatch(r"(\d+)([MY])", tenor)
    if not m:
        raise ValueError("plazo no reconocido: %r" % tenor)
    n = int(m.group(1))
    return round(n * 365 / 12) if m.group(2) == "M" else n * 365


def load_swap_quotes(path: Any) -> Optional[Dict[str, Any]]:
    """Lee `cotizaciones.json` de QuantSuite: `{"date", "source", "rates": {plazo: tasa}}`.

    Devuelve `None` si no hay ruta, no existe o no tiene la forma esperada: `MKT-LIVE` vuelve
    entonces a la aproximación con el Tesoro en lugar de fallar.
    """
    if not path:
        return None
    try:
        with open(path, encoding="utf-8") as f:
            raw = json.load(f)
        rates = {str(t): float(r) for t, r in raw["tasas"]}
        when = date.fromisoformat(raw["fecha"]).isoformat()
    except (OSError, ValueError, KeyError, TypeError):
        return None
    rates = {t: r for t, r in rates.items() if math.isfinite(r) and -0.05 < r < 0.5}
    if len(rates) < 2:
        return None
    return {"date": when, "source": str(raw.get("fuente") or "QuantSuite"), "rates": rates}


def swap_rate(rates: Dict[str, float], days: int) -> Tuple[Optional[float], bool]:
    """`(tasa, interpolada)` para un plazo en días; `(None, False)` fuera del rango cotizado."""
    pts = sorted((tenor_days(t), r) for t, r in rates.items())
    for d, r in pts:
        if d == days:
            return r, False
    for (d0, r0), (d1, r1) in zip(pts, pts[1:]):
        if d0 < days < d1:
            return r0 + (r1 - r0) * (days - d0) / (d1 - d0), True
    return None, False


def window(values: Sequence[float], what: str = "serie") -> List[float]:
    """Últimas `MAX_CHANGES + 1` observaciones; con menos de `MIN_CHANGES + 1`, 409."""
    changes = max(len(values) - 1, 0)
    if changes < marketdata.MIN_CHANGES:
        raise ApiError(
            409,
            "Historia insuficiente: %d cambios diarios de %s (mínimo %d)"
            % (changes, what, marketdata.MIN_CHANGES),
        )
    return list(values[-(marketdata.MAX_CHANGES + 1):])


def sample_std(xs: Sequence[float]) -> float:
    """Desviación estándar muestral (ddof = 1)."""
    return statistics.stdev(xs)


def daily_vol_bp(yields_decimal: Sequence[float]) -> Tuple[float, int]:
    """`(desviación estándar del cambio diario en pb, N de cambios usados)`."""
    obs = window(yields_decimal, "5Y")
    return sample_std([(b - a) * 10000.0 for a, b in zip(obs, obs[1:])]), len(obs) - 1


def daily_vol_logret(spots: Sequence[Optional[float]]) -> Tuple[float, int]:
    """`(desviación estándar del rendimiento logarítmico diario, N de cambios usados)`.

    Las observaciones faltantes (`None`, no finitas o ≤ 0) se descartan antes de tomar la
    ventana, de modo que el rendimiento une a las válidas vecinas.
    """
    valid = [s for s in spots if s is not None and math.isfinite(s) and s > 0]
    obs = window(valid, "USDMXN")
    return sample_std([math.log(b / a) for a, b in zip(obs, obs[1:])]), len(obs) - 1


def _sources(
    treasury_date: str,
    fx_date: str,
    n_sofr: int,
    n_fx: int,
    swaps: Optional[Dict[str, Any]] = None,
    interpolated: Sequence[str] = (),
) -> Dict[str, Dict[str, Any]]:
    def synthetic(label: str) -> Dict[str, Any]:
        return {"kind": "synthetic", "label": label, "as_of": None}

    if swaps is None:
        sofr_curve = {
            "kind": "proxy",
            "label": "Aproximada: 1D = SOFR overnight (FRBNY); resto = Treasuries par "
            "(Treasury.gov) en convención OIS, sin spread de swap",
            "as_of": treasury_date,
        }
    else:
        sofr_curve = {
            "kind": "live",
            "label": "1D = SOFR overnight (FRBNY); resto = tasas swap SOFR publicadas (%s, vía "
            "QuantSuite)%s"
            % (
                swaps["source"],
                "; interpolado linealmente: %s" % ", ".join(interpolated) if interpolated else "",
            ),
            "as_of": swaps["date"],
        }
    return {
        "curve:TIIE-F": synthetic("Sintética: sin datos libres (Banxico exige token)"),
        "curve:SOFR": sofr_curve,
        "spot": {
            "kind": "live",
            "label": "FRED DEXMXUS (mediodía de Nueva York; no es el FIX de Banxico)",
            "as_of": fx_date,
        },
        "surface": synthetic("Sintética: sin datos libres de volatilidad USDMXN"),
        "hw": synthetic("Sintéticos (heredados de MX-DEMO)"),
        "factor_vols": {
            "kind": "mixed",
            "label": "SOFR (%d cambios diarios) y USDMXN (%d cambios diarios) medidas; "
            "TIIE-F sintética" % (n_sofr, n_fx),
            "as_of": treasury_date,
        },
        "factor_corr": synthetic("Sintéticas (heredadas de MX-DEMO)"),
    }


def build_live_data(
    curve: Dict[str, Any],
    sofr: Dict[str, Any],
    history_5y: Sequence[Tuple[str, float]],
    fx_series: Sequence[Tuple[str, float]],
    swaps: Optional[Dict[str, Any]] = None,
) -> Tuple[str, Dict[str, Any]]:
    """`(as_of, data)` de `MKT-LIVE`; parte de `seed_market.demo_data()` (no de la fila `MX-DEMO`).

    `curve`, `sofr` y `history_5y` tienen la forma de `marketdata`; `fx_series` es la de
    `fred.parse_dexmxus` (ascendente, solo observaciones válidas); `swaps` la de
    `load_swap_quotes`, que se usa solo si no es más vieja que `SWAPS_MAX_AGE_DAYS` respecto del
    Tesoro y cubre todos los pilares. Función pura.
    """
    vol_sofr_bp, n_sofr = daily_vol_bp([y for _, y in history_5y])
    vol_fx, n_fx = daily_vol_logret([s for _, s in fx_series])
    fx_date, spot = fx_series[-1]

    data = copy.deepcopy(seed_market.demo_data())
    rates = {}
    interpolated: List[str] = []
    if swaps is not None:
        age = date.fromisoformat(curve["date"]) - date.fromisoformat(swaps["date"])
        if age.days > SWAPS_MAX_AGE_DAYS:
            swaps = None
    for label, days, tenor in SOFR_PILLARS:
        if tenor is None:
            rates["SOFR:%s" % label] = sofr["rate"]
            continue
        if swaps is not None:
            r, interp = swap_rate(swaps["rates"], days)
            if r is None:  # pilar fuera de lo cotizado: no se mezclan fuentes en la curva
                swaps, interpolated = None, []
                break
            rates["SOFR:%s" % label] = r
            if interp:
                interpolated.append(label)
    if swaps is None:
        for label, days, tenor in SOFR_PILLARS:
            if tenor is not None:
                rates["SOFR:%s" % label] = treasury_to_ois(curve["yields"][tenor], days)
    for quote in data["quotes"]:
        if quote["id"] in rates:
            quote["rate"] = round(rates[quote["id"]], 6)
    data["fx"]["spot"] = spot
    names = data["factors"]["names"]
    data["factors"]["daily_vols"][names.index("SOFR")] = vol_sofr_bp
    data["factors"]["daily_vols"][names.index("USDMXN")] = vol_fx
    data["sources"] = _sources(curve["date"], fx_date, n_sofr, n_fx, swaps, interpolated)
    return curve["date"], data


def live_label(data: Dict[str, Any]) -> str:
    """Etiqueta de la fila: dice si la curva SOFR salió de swaps publicados o quedó aproximada."""
    return LIVE_LABEL_SWAPS if data["sources"]["curve:SOFR"]["kind"] == "live" else LIVE_LABEL


def save_live(conn: sqlite3.Connection, as_of: str, data: Dict[str, Any]) -> None:
    """Guarda `MKT-LIVE` con una sola sentencia, tras serializar y armar el bootstrap.

    Si algo falla antes (JSON no finito, bootstrap) no se escribe nada. Sin commit.
    """
    payload = json.dumps(data, allow_nan=False)
    _build_context(LIVE_ID, as_of, data)
    conn.execute(
        "INSERT OR REPLACE INTO snapshots (id, label, synthetic, as_of, data) "
        "VALUES (?, ?, 1, ?, ?)",
        (LIVE_ID, live_label(data), as_of, payload),
    )


def rebuild_live(
    conn: sqlite3.Connection,
    mdf_db: Any,
    fx_series: Sequence[Tuple[str, float]],
    swaps_path: Any = None,
) -> Dict[str, Any]:
    """Lee MarketDataFeed, arma y guarda `MKT-LIVE`; sin commit.

    Devuelve `treasury_latest`, `sofr_latest`, `fred_latest`, `swaps_latest` (fecha de las tasas
    swap de QuantSuite usadas, o `None` si la curva quedó aproximada), `as_of` y `created`
    (`MKT-LIVE` no existía). Los `ApiError(409)` de la lectura y de las ventanas se propagan.
    """
    curve = marketdata.latest_treasury_curve(mdf_db)
    sofr = marketdata.latest_sofr(mdf_db)
    history = marketdata.treasury_5y_history(mdf_db)
    as_of, data = build_live_data(curve, sofr, history, fx_series, load_swap_quotes(swaps_path))
    swaps_used = data["sources"]["curve:SOFR"]["kind"] == "live"
    created = (
        conn.execute("SELECT 1 FROM snapshots WHERE id = ?", (LIVE_ID,)).fetchone() is None
    )
    save_live(conn, as_of, data)
    return {
        "treasury_latest": curve["date"],
        "sofr_latest": sofr["date"],
        "fred_latest": fx_series[-1][0],
        "swaps_latest": data["sources"]["curve:SOFR"]["as_of"] if swaps_used else None,
        "as_of": as_of,
        "created": created,
    }
