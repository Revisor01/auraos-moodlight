# -*- coding: utf-8 -*-
"""Abruf der ersten Schlagzeilen eines RSS-Feeds, gemeinsam für /api/news und den Worker."""

import logging
from typing import List, Optional, Tuple

import feedparser
import requests

logger = logging.getLogger(__name__)

TIMEOUT = "Timeout"
ABRUFFEHLER = "Abruffehler"
FORMATFEHLER = "Formatfehler"
FEHLER = "Fehler"

TIMEOUT_S = 10


def schlagzeilen_holen(quelle: str, url: str, anzahl: int,
                       user_agent: str) -> Tuple[List[Tuple[str, Optional[str]]], Optional[str]]:
    """Gibt (Liste von (Titel, Link), Grund) zurück; Grund ist None bei Erfolg, sonst eine der Konstanten."""
    try:
        try:
            response = requests.get(url, timeout=TIMEOUT_S, headers={'User-Agent': user_agent})
            response.raise_for_status()
            feed = feedparser.parse(response.content)
        except requests.exceptions.Timeout:
            logger.warning(f"Überspringe Feed von {quelle} wegen Timeout ({TIMEOUT_S}s).")
            return [], TIMEOUT
        except requests.exceptions.RequestException as e:
            logger.warning(f"Fehler beim Abrufen von {quelle}: {e}")
            return [], ABRUFFEHLER

        if feed.bozo and isinstance(feed.bozo_exception, Exception):
            logger.warning(f"Überspringe fehlerhaften Feed (bozo) von {quelle}: {feed.bozo_exception}")
            return [], FORMATFEHLER

        eintraege = []
        for entry in feed.entries or []:
            if len(eintraege) >= anzahl:
                break
            title = getattr(entry, 'title', None)
            if title and title.strip():
                eintraege.append((title.strip(), getattr(entry, 'link', None)))
        return eintraege, None

    except Exception as e:
        logger.error(f"Fehler beim Abrufen/Parsen des Feeds von {quelle}: {e}", exc_info=True)
        return [], FEHLER
