# -*- coding: utf-8 -*-
"""Sicherheitsheader und Skript-Nonce für die HTML-Seiten des Admin-Backends."""

import secrets
from typing import Optional

from flask import g


def neue_nonce() -> str:
    return secrets.token_urlsafe(16)


def content_security_policy(nonce: Optional[str]) -> str:
    # Inline-Styles bleiben erlaubt: die Templates setzen sie in style-Attributen und HTML-Zusammenbauten.
    skripte = f"'nonce-{nonce}'" if nonce else "'none'"
    return "; ".join([
        "default-src 'self'",
        f"script-src {skripte}",
        "style-src 'self' 'unsafe-inline'",
        "img-src 'self' data:",
        "connect-src 'self'",
        "object-src 'none'",
        "base-uri 'none'",
        "form-action 'self'",
        "frame-ancestors 'none'",
    ])


def sicherheitsheader(mimetype: Optional[str], nonce: Optional[str]) -> dict:
    # Nur HTML: Antworten an die Lampe bleiben Byte für Byte, wie sie sind.
    if mimetype != 'text/html':
        return {}
    return {
        'Content-Security-Policy': content_security_policy(nonce),
        'X-Content-Type-Options': 'nosniff',
        'X-Frame-Options': 'DENY',
    }


def registriere_sicherheitsheader(app) -> None:
    @app.context_processor
    def _nonce_fuer_templates():
        if 'csp_nonce' not in g:
            g.csp_nonce = neue_nonce()
        return {'csp_nonce': g.csp_nonce}

    @app.after_request
    def _sicherheitsheader_setzen(response):
        for name, wert in sicherheitsheader(response.mimetype, g.get('csp_nonce')).items():
            response.headers.setdefault(name, wert)
        return response
