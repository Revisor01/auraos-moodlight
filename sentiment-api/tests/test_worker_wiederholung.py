# -*- coding: utf-8 -*-
"""Unit-Tests: nach vorübergehenden Fehlern versucht der Worker es früher erneut."""

import sys
import os
import time
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

sys.modules.setdefault('psycopg2', MagicMock())
sys.modules.setdefault('psycopg2.extras', MagicMock())
sys.modules.setdefault('psycopg2.pool', MagicMock())
sys.modules.setdefault('redis', MagicMock())

import background_worker  # noqa: E402
from background_worker import SentimentUpdateWorker  # noqa: E402


def _worker(intervall=1800):
    app = MagicMock()
    app.app_context.return_value.__enter__ = MagicMock(return_value=None)
    app.app_context.return_value.__exit__ = MagicMock(return_value=False)
    return SentimentUpdateWorker(app=app, analyze_function=MagicMock(), interval_seconds=intervall)


class TestNaechsterAbstand(unittest.TestCase):

    def test_voruebergehende_gruende_fuenf_minuten(self):
        worker = _worker(1800)
        for grund in ("verbindung", "rate_limit", "anbieter_stoerung", "antwort_unvollstaendig", "keine_schlagzeilen"):
            self.assertEqual(worker._naechster_abstand(grund), 300, grund)

    def test_guthaben_auth_sonstiges_erfolg_volles_intervall(self):
        worker = _worker(1800)
        for grund in ("guthaben", "auth", "sonstiges", None):
            self.assertEqual(worker._naechster_abstand(grund), 1800, grund)

    def test_nie_laenger_als_das_intervall(self):
        worker = _worker(120)
        self.assertEqual(worker._naechster_abstand("verbindung"), 120)


class TestWorkerLoopWiederholung(unittest.TestCase):

    def _laeufe(self, grund):
        worker = _worker(3600)

        def lauf():
            # Erster Lauf kommt über das kurze Intervall; danach wieder lang, ohne Wake-Event.
            worker.interval_seconds = 3600
            return grund

        with patch.object(background_worker, 'WIEDERHOLUNG_NACH_FEHLER_S', 0.5), \
                patch.object(worker, '_perform_update', side_effect=lauf) as perform:
            worker.start()
            time.sleep(0.2)
            worker.reconfigure(interval_seconds=1)
            time.sleep(2.5)
            worker.stop()
        return perform.call_count

    def test_verbindungsfehler_zweiter_lauf_nach_wiederholungsabstand(self):
        self.assertGreaterEqual(self._laeufe("verbindung"), 2)

    def test_guthaben_wartet_volles_intervall(self):
        self.assertEqual(self._laeufe("guthaben"), 1)

    def test_erfolg_wartet_volles_intervall(self):
        self.assertEqual(self._laeufe(None), 1)


if __name__ == '__main__':
    unittest.main(verbosity=2)
