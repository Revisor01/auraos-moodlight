# -*- coding: utf-8 -*-
"""Tests: /api/moodlight/history und /devices begrenzen hours und limit statt mit 500 abzubrechen."""

import os
import sys
import unittest
from datetime import datetime, timedelta, timezone
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
sys.path.insert(0, os.path.dirname(__file__))

sys.modules.setdefault('psycopg2', MagicMock())
sys.modules.setdefault('psycopg2.extras', MagicMock())
sys.modules.setdefault('psycopg2.pool', MagicMock())
sys.modules.setdefault('redis', MagicMock())
sys.modules.setdefault('feedparser', MagicMock())
sys.modules.setdefault('requests', MagicMock())
sys.modules.setdefault('anthropic', MagicMock())

import moodlight_extensions as ext  # noqa: E402


class _Args(dict):
    """Wie werkzeugs MultiDict.get: ein nicht umwandelbarer Wert ergibt den Standard."""

    def get(self, key, default=None, type=None):
        if key not in self:
            return default
        if type is None:
            return self[key]
        try:
            return type(self[key])
        except (TypeError, ValueError):
            return default


class _RoutenSammler:
    def __init__(self):
        self.routen = {}

    def route(self, pfad, methods=('GET',)):
        def decorator(f):
            for methode in methods:
                self.routen[(pfad, methode)] = f
            return f
        return decorator


def _routen():
    sammler = _RoutenSammler()
    ext.register_moodlight_endpoints(sammler)
    return sammler.routen


class _Basis(unittest.TestCase):

    def setUp(self):
        self.routen = _routen()
        self.db = MagicMock()
        self.db.get_sentiment_history.return_value = [
            {'timestamp': datetime(2026, 12, 1, tzinfo=timezone.utc), 'sentiment_score': 0.1}
        ]
        self.db.get_active_devices.return_value = []
        cache = MagicMock()
        cache.get.return_value = None
        sitzung = MagicMock()
        sitzung.get = MagicMock(side_effect=lambda key, default=None: key == 'authenticated' or default)
        self.patches = [
            patch.object(ext, 'jsonify', MagicMock(side_effect=lambda daten: daten)),
            patch.object(ext, 'get_database', MagicMock(return_value=self.db)),
            patch.object(ext, 'get_cache', MagicMock(return_value=cache)),
            patch.object(ext, 'session', sitzung),
        ]
        for p in self.patches:
            p.start()

    def tearDown(self):
        for p in self.patches:
            p.stop()

    def _aufruf(self, pfad, **args):
        anfrage = MagicMock()
        anfrage.args = _Args({k: str(v) for k, v in args.items()})
        with patch.object(ext, 'request', anfrage):
            return self.routen[(pfad, 'GET')]()


class TestBegrenzteGanzzahl(unittest.TestCase):

    def test_fehlend_oder_kein_zahlwert_ergibt_standard(self):
        self.assertEqual(ext.begrenzte_ganzzahl(None, 7, 100, 'x'), (7, None))
        self.assertEqual(ext.begrenzte_ganzzahl('abc', 7, 100, 'x'), (7, None))

    def test_verboten_null_und_negativ(self):
        self.assertEqual(ext.begrenzte_ganzzahl('0', 7, 100, 'limit'), (None, "'limit' muss mindestens 1 sein"))
        self.assertEqual(ext.begrenzte_ganzzahl('-5', 7, 100, 'hours'), (None, "'hours' muss mindestens 1 sein"))

    def test_erlaubt_im_bereich_und_gedeckelt(self):
        self.assertEqual(ext.begrenzte_ganzzahl('42', 7, 100, 'x'), (42, None))
        self.assertEqual(ext.begrenzte_ganzzahl(str(10 ** 30), 7, 100, 'x'), (100, None))


class TestHistory(_Basis):
    PFAD = '/api/moodlight/history'

    def test_verboten_negatives_limit_400_ohne_datenbank(self):
        antwort = self._aufruf(self.PFAD, limit=-1)
        self.assertEqual(antwort, ({"error": "'limit' muss mindestens 1 sein"}, 400))
        self.db.get_sentiment_history.assert_not_called()

    def test_verboten_limit_null_400(self):
        antwort = self._aufruf(self.PFAD, limit=0)
        self.assertEqual(antwort[1], 400)
        self.db.get_sentiment_history.assert_not_called()

    def test_verboten_negative_stunden_400(self):
        antwort = self._aufruf(self.PFAD, hours=-5)
        self.assertEqual(antwort, ({"error": "'hours' muss mindestens 1 sein"}, 400))
        self.db.get_sentiment_history.assert_not_called()

    def test_riesige_stunden_werden_gedeckelt_statt_500(self):
        antwort = self._aufruf(self.PFAD, hours=10 ** 12)
        self.assertEqual(antwort['count'], 1)
        von, bis, limit = self.db.get_sentiment_history.call_args[0]
        self.assertEqual(round((bis - von) / timedelta(hours=1)), ext.MAX_HOURS)
        self.assertEqual(limit, 50000)

    def test_riesiges_limit_wird_gedeckelt(self):
        self._aufruf(self.PFAD, limit=10 ** 9)
        self.assertEqual(self.db.get_sentiment_history.call_args[0][2], 50000)

    def test_erlaubt_aufruf_der_lampe_unveraendert(self):
        antwort = self._aufruf(self.PFAD, hours=720)
        self.assertEqual(antwort, {
            "count": 1,
            "data": [{'timestamp': '2026-12-01T00:00:00+00:00', 'sentiment_score': 0.1}],
        })
        von, bis, limit = self.db.get_sentiment_history.call_args[0]
        self.assertEqual(round((bis - von) / timedelta(hours=1)), 720)
        self.assertEqual(limit, 50000)

    def test_erlaubt_ohne_parameter_sieben_tage(self):
        self._aufruf(self.PFAD)
        von, bis, limit = self.db.get_sentiment_history.call_args[0]
        self.assertEqual(round((bis - von) / timedelta(hours=1)), 168)
        self.assertEqual(limit, 50000)


class TestDevicesStunden(_Basis):
    PFAD = '/api/moodlight/devices'

    def test_verboten_negative_stunden_400(self):
        antwort = self._aufruf(self.PFAD, hours=-1)
        self.assertEqual(antwort, ({"status": "error", "message": "'hours' muss mindestens 1 sein"}, 400))
        self.db.get_active_devices.assert_not_called()

    def test_riesige_stunden_werden_gedeckelt(self):
        self._aufruf(self.PFAD, hours=10 ** 12)
        self.db.get_active_devices.assert_called_once_with(hours=ext.MAX_HOURS)

    def test_erlaubt_standard_zwei_stunden(self):
        antwort = self._aufruf(self.PFAD)
        self.assertEqual(antwort, {"status": "success", "count": 0, "devices": []})
        self.db.get_active_devices.assert_called_once_with(hours=2)


if __name__ == '__main__':
    unittest.main(verbosity=2)
