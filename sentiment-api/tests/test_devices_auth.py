# -*- coding: utf-8 -*-
"""Tests: die Geräteliste mit Namen, Firmware und Adresse gibt es nur mit Admin-Sitzung."""

import os
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.dirname(__file__))

from test_history_parameter import _Basis, ext  # noqa: E402


class TestDevicesAuth(_Basis):
    PFAD = '/api/moodlight/devices'

    def _ohne_sitzung(self):
        sitzung = MagicMock()
        sitzung.get = MagicMock(side_effect=lambda key, default=None: default)
        return patch.object(ext, 'session', sitzung)

    def test_verboten_ohne_sitzung_401_und_keine_abfrage(self):
        with self._ohne_sitzung():
            antwort = self._aufruf(self.PFAD)
        self.assertEqual(antwort, ({"status": "error", "message": "Nicht authentifiziert"}, 401))
        self.db.get_active_devices.assert_not_called()

    def test_erlaubt_mit_sitzung(self):
        self.db.get_active_devices.return_value = [{'device_id': 'lampe-1', 'minutes_since_last_seen': 5}]
        antwort = self._aufruf(self.PFAD)
        self.assertEqual(antwort, {
            "status": "success",
            "count": 1,
            "devices": [{'device_id': 'lampe-1', 'minutes_since_last_seen': 5, 'online': True}],
        })

    def test_erlaubt_lampen_endpunkt_bleibt_ohne_sitzung(self):
        self.db.get_latest_sentiment.return_value = None
        with self._ohne_sitzung():
            antwort = self._aufruf('/api/moodlight/current')
        self.assertEqual(antwort, ({"status": "error", "message": "Keine Sentiment-Daten verfügbar"}, 503))


if __name__ == '__main__':
    unittest.main(verbosity=2)
