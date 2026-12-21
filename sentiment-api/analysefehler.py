"""Gründe, an denen eine Sentiment-Analyse scheitern kann, und deren Einordnung."""

import threading
from typing import Optional

GUTHABEN = "guthaben"
AUTH = "auth"
RATE_LIMIT = "rate_limit"
VERBINDUNG = "verbindung"
ANBIETER_STOERUNG = "anbieter_stoerung"
ANTWORT_UNVOLLSTAENDIG = "antwort_unvollstaendig"
KEINE_SCHLAGZEILEN = "keine_schlagzeilen"
SONSTIGES = "sonstiges"

# Nur diese Gründe vergehen von selbst; Guthaben und Schlüssel braucht einen Menschen.
VORUEBERGEHEND = frozenset({RATE_LIMIT, VERBINDUNG, ANBIETER_STOERUNG, ANTWORT_UNVOLLSTAENDIG, KEINE_SCHLAGZEILEN})

# Thread-lokal, weil Worker und Dashboard-Anfragen gleichzeitig analysieren können.
_letzter = threading.local()


def grund_aus_status(status_code: Optional[int], text: Optional[str]) -> str:
    """Ordnet eine HTTP-Fehlerantwort der Anthropic-API einem Grund zu."""
    if status_code in (401, 403):
        return AUTH
    if status_code == 429:
        return RATE_LIMIT
    if status_code == 400 and "credit balance" in (text or "").lower():
        return GUTHABEN
    if status_code is not None and status_code >= 500:
        return ANBIETER_STOERUNG
    return SONSTIGES


def merken(grund: Optional[str]) -> None:
    """Hält den Grund des letzten Fehlschlags im aktuellen Thread fest."""
    _letzter.grund = grund


def letzter_grund() -> Optional[str]:
    """Grund des letzten Fehlschlags im aktuellen Thread, None ohne Fehlschlag."""
    return getattr(_letzter, "grund", None)
