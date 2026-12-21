# -*- coding: utf-8 -*-
"""Zur Laufzeit änderbarer Zustand der API: Anthropic-Client und Hash des Admin-Passworts."""

# Eigenes Modul statt Globals in app.py: unter "python app.py" ist app.py __main__, ein "import app" lüde alles doppelt.

from typing import Optional

ANTHROPIC_TIMEOUT_S = 45.0

_anthropic_client = None
_admin_password_hash: Optional[str] = None


def anthropic_client():
    """Aktueller Anthropic-Client, None ohne gültigen Schlüssel."""
    return _anthropic_client


def anthropic_client_setzen(api_key: str):
    """Legt mit dem Schlüssel einen neuen Client an, setzt ihn und gibt ihn zurück."""
    import anthropic

    global _anthropic_client
    _anthropic_client = anthropic.Anthropic(api_key=api_key, timeout=ANTHROPIC_TIMEOUT_S)
    return _anthropic_client


def admin_password_hash() -> Optional[str]:
    """Hash des Admin-Passworts, None wenn keins gesetzt ist."""
    return _admin_password_hash


def admin_password_hash_setzen(neuer_hash: Optional[str]) -> None:
    global _admin_password_hash
    _admin_password_hash = neuer_hash
