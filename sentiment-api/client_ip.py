# -*- coding: utf-8 -*-
"""Client-Adresse hinter dem vorgeschalteten Proxy, für Login-Sperre und Geräte-Tracking."""

import ipaddress


# Der vorgeschaltete Proxy überschreibt X-Real-IP; remote_addr ist für alle Clients dieselbe Proxy-Adresse.
def ermittle_client_ip(anfrage) -> str:
    real = (anfrage.headers.get('X-Real-IP') or '').strip()
    try:
        ipaddress.ip_address(real)
        return real
    except ValueError:
        return anfrage.remote_addr or 'unknown'
