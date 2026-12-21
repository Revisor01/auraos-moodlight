# -*- coding: utf-8 -*-
"""Unit-Tests: Fehlergrund der Analyse wird erkannt, gemerkt und im Health-Check gezeigt."""

import sys
import os
import threading
import unittest
from datetime import datetime, timezone
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

sys.modules.setdefault('psycopg2', MagicMock())
sys.modules.setdefault('psycopg2.extras', MagicMock())
sys.modules.setdefault('psycopg2.pool', MagicMock())
sys.modules.setdefault('redis', MagicMock())
sys.modules.setdefault('feedparser', MagicMock())
sys.modules.setdefault('requests', MagicMock())

sys.path.insert(0, os.path.dirname(__file__))
from test_login_rate_limit import _install_flask_stub  # noqa: E402
import laufzeit  # noqa: E402

import analysefehler  # noqa: E402

GUTHABEN_BODY = ('{"type":"error","error":{"type":"invalid_request_error",'
                 '"message":"Your credit balance is too low to access the Anthropic API."}}')


class FakeConnectionError(Exception):
    pass


class FakeRateLimitError(Exception):
    pass


class FakeStatusError(Exception):
    def __init__(self, status_code, body):
        super().__init__(body)
        self.status_code = status_code
        self.message = body
        self.response = SimpleNamespace(text=body)


class TestGrundAusStatus(unittest.TestCase):

    def test_guthaben_400_mit_credit_balance(self):
        self.assertEqual(analysefehler.grund_aus_status(400, GUTHABEN_BODY), "guthaben")

    def test_400_ohne_credit_balance_ist_sonstiges(self):
        self.assertEqual(analysefehler.grund_aus_status(400, '{"message":"max_tokens too large"}'), "sonstiges")

    def test_auth_401_und_403(self):
        self.assertEqual(analysefehler.grund_aus_status(401, ""), "auth")
        self.assertEqual(analysefehler.grund_aus_status(403, ""), "auth")

    def test_rate_limit_429(self):
        self.assertEqual(analysefehler.grund_aus_status(429, ""), "rate_limit")

    def test_ueberlastet_529_und_500(self):
        self.assertEqual(analysefehler.grund_aus_status(529, ""), "anbieter_stoerung")
        self.assertEqual(analysefehler.grund_aus_status(500, None), "anbieter_stoerung")

    def test_voruebergehend_ohne_guthaben_auth_sonstiges(self):
        self.assertEqual(
            analysefehler.VORUEBERGEHEND,
            frozenset({"rate_limit", "verbindung", "anbieter_stoerung", "antwort_unvollstaendig", "keine_schlagzeilen"}),
        )

    def test_grund_ist_je_thread_getrennt(self):
        analysefehler.merken("guthaben")
        anderer = []
        t = threading.Thread(target=lambda: anderer.append(analysefehler.letzter_grund()))
        t.start()
        t.join()
        self.assertEqual(anderer, [None])
        self.assertEqual(analysefehler.letzter_grund(), "guthaben")
        analysefehler.merken(None)


class TestAnalyzeSentimentClaudeGrund(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        if 'app' not in sys.modules:
            _install_flask_stub()
        os.environ['SECRET_KEY'] = 'test-secret-key-for-unit-tests'
        mock_db = MagicMock()
        mock_db.get_setting.return_value = None
        mock_db.get_active_feeds.return_value = []
        with patch('database.get_database', return_value=mock_db):
            import app as app_module
        cls.app = app_module

    def _analyse(self, create):
        client = MagicMock()
        client.messages.create = create
        with patch.object(laufzeit, '_anthropic_client', client), \
                patch.object(self.app, 'APIConnectionError', FakeConnectionError), \
                patch.object(self.app, 'RateLimitError', FakeRateLimitError), \
                patch.object(self.app, 'APIStatusError', FakeStatusError), \
                self.assertLogs(level='DEBUG') as logs:
            ergebnis = self.app.analyze_sentiment_claude(["a", "b"])
        return ergebnis, logs.output

    def test_guthaben_leer_grund_und_eine_klare_fehlerzeile(self):
        ergebnis, logs = self._analyse(MagicMock(side_effect=FakeStatusError(400, GUTHABEN_BODY)))
        self.assertIsNone(ergebnis)
        self.assertEqual(analysefehler.letzter_grund(), "guthaben")
        fehler = [z for z in logs if z.startswith("ERROR")]
        self.assertEqual(len(fehler), 1)
        self.assertIn("Guthaben aufgebraucht", fehler[0])
        self.assertNotIn("credit balance", fehler[0])

    def test_schluessel_abgelehnt_ist_auth(self):
        ergebnis, logs = self._analyse(MagicMock(side_effect=FakeStatusError(401, '{"message":"invalid x-api-key"}')))
        self.assertIsNone(ergebnis)
        self.assertEqual(analysefehler.letzter_grund(), "auth")
        self.assertEqual(len([z for z in logs if z.startswith("ERROR")]), 1)

    def test_verbindungsfehler(self):
        self._analyse(MagicMock(side_effect=FakeConnectionError("weg")))
        self.assertEqual(analysefehler.letzter_grund(), "verbindung")

    def test_rate_limit(self):
        self._analyse(MagicMock(side_effect=FakeRateLimitError("zu viel")))
        self.assertEqual(analysefehler.letzter_grund(), "rate_limit")

    def test_teilparse_ist_antwort_unvollstaendig(self):
        antwort = SimpleNamespace(content=[SimpleNamespace(type="text", text="1: 0.2")])
        ergebnis, _ = self._analyse(MagicMock(return_value=antwort))
        self.assertIsNone(ergebnis)
        self.assertEqual(analysefehler.letzter_grund(), "antwort_unvollstaendig")

    def test_erfolg_setzt_alten_grund_zurueck(self):
        analysefehler.merken("guthaben")
        antwort = SimpleNamespace(content=[SimpleNamespace(type="text", text="1: 0.2\n2: -0.4")])
        ergebnis, _ = self._analyse(MagicMock(return_value=antwort))
        self.assertEqual(ergebnis, [0.2, -0.4])
        self.assertIsNone(analysefehler.letzter_grund())

    def test_ohne_client_ist_auth(self):
        with patch.object(laufzeit, '_anthropic_client', None):
            self.assertIsNone(self.app.analyze_sentiment_claude(["a"]))
        self.assertEqual(analysefehler.letzter_grund(), "auth")


class TestWorkerMerktFehlschlag(unittest.TestCase):

    def _worker(self, analyze):
        from background_worker import SentimentUpdateWorker
        return SentimentUpdateWorker(app=MagicMock(), analyze_function=analyze)

    def _lauf(self, worker, headlines):
        db = MagicMock()
        db.get_active_feeds.return_value = [{'id': 1, 'name': 'Feed', 'url': 'https://example.test/rss'}]
        db.save_sentiment.return_value = 7
        with patch.object(worker, '_fetch_headlines', return_value=headlines), \
                patch('background_worker.get_database', return_value=db), \
                patch('background_worker.get_cache', return_value=MagicMock()):
            return worker._do_perform_update()

    def test_analysefehler_grund_wird_mit_zeit_gemerkt(self):
        def analyse(_):
            analysefehler.merken("guthaben")
            return None
        worker = self._worker(analyse)
        vorher = datetime.now(timezone.utc)
        grund = self._lauf(worker, [{'headline': 'x', 'source': 'Feed', 'link': None, 'feed_id': 1}])
        self.assertEqual(grund, "guthaben")
        self.assertEqual(worker.letzter_fehlschlag["reason"], "guthaben")
        zeit = datetime.fromisoformat(worker.letzter_fehlschlag["time"])
        self.assertGreaterEqual(zeit, vorher)
        self.assertEqual(sorted(worker.letzter_fehlschlag), ["reason", "time"])

    def test_none_ohne_gemerkten_grund_ist_sonstiges(self):
        analysefehler.merken("verbindung")
        worker = self._worker(MagicMock(return_value=None))
        grund = self._lauf(worker, [{'headline': 'x', 'source': 'Feed', 'link': None, 'feed_id': 1}])
        self.assertEqual(grund, "sonstiges")

    def test_keine_schlagzeilen(self):
        worker = self._worker(MagicMock())
        self.assertEqual(self._lauf(worker, []), "keine_schlagzeilen")
        self.assertEqual(worker.letzter_fehlschlag["reason"], "keine_schlagzeilen")

    def test_erfolg_liefert_none_und_merkt_nichts(self):
        worker = self._worker(MagicMock(return_value={
            "results": [], "total_sentiment": 0.1,
            "statistics": {"analyzed_count": 1, "sentiment_distribution": {}}}))
        self.assertIsNone(self._lauf(worker, [{'headline': 'x', 'source': 'Feed', 'link': None, 'feed_id': 1}]))
        self.assertIsNone(worker.letzter_fehlschlag)

    def test_manueller_trigger_merkt_grund(self):
        def analyse(_):
            analysefehler.merken("auth")
            return None
        worker = self._worker(analyse)
        db = MagicMock()
        db.get_active_feeds.return_value = []
        with patch.object(worker, '_fetch_headlines', return_value=[{'headline': 'x'}]), \
                patch('background_worker.get_database', return_value=db):
            with self.assertRaises(RuntimeError):
                worker.trigger()
        self.assertEqual(worker.letzter_fehlschlag["reason"], "auth")


class TestHealthZeigtLetztenFehler(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        TestAnalyzeSentimentClaudeGrund.setUpClass()
        cls.app = TestAnalyzeSentimentClaudeGrund.app

    def _health(self, worker):
        db = MagicMock()
        db.check_connection_health.return_value = {'connected': True, 'pool_available': True, 'total_records': 3}
        db.get_latest_sentiment.return_value = {"timestamp": datetime.now(timezone.utc)}
        with patch('database.get_database', return_value=db), \
                patch('background_worker.get_background_worker', return_value=worker), \
                patch.object(laufzeit, '_anthropic_client', MagicMock()), \
                patch.object(self.app, 'jsonify', MagicMock(side_effect=lambda body: body)):
            return self.app.health_check()

    def test_letzter_fehler_mit_zeit_und_grund(self):
        worker = SimpleNamespace(interval_seconds=1800,
                                 letzter_fehlschlag={"time": "2026-12-20T08:00:00+00:00", "reason": "guthaben"})
        body, code = self._health(worker)
        self.assertEqual(code, 200)
        self.assertEqual(body["status"], "healthy")
        self.assertEqual(body["checks"]["analysis"]["last_error"],
                         {"time": "2026-12-20T08:00:00+00:00", "reason": "guthaben"})
        self.assertEqual(body["checks"]["analysis"]["status"], "healthy")
        self.assertEqual(body["checks"]["analysis"]["age_minutes"], 0)

    def test_ohne_fehlschlag_ist_last_error_none(self):
        worker = SimpleNamespace(interval_seconds=1800, letzter_fehlschlag=None)
        body, _ = self._health(worker)
        self.assertIsNone(body["checks"]["analysis"]["last_error"])


if __name__ == '__main__':
    unittest.main(verbosity=2)
