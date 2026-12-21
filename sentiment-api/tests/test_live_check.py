# -*- coding: utf-8 -*-
"""Unit-Tests: /api/live prüft nur Prozess und Datenbank, nicht das Alter der Analyse."""

import sys
import os
import unittest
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


class TestLiveCheck(unittest.TestCase):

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
        cls.app_module = app_module

    def _aufruf(self, db):
        jsonify = MagicMock(side_effect=lambda body: body)
        with patch('database.get_database', return_value=db), \
                patch.object(self.app_module, 'jsonify', jsonify):
            return self.app_module.live_check()

    def test_datenbank_antwortet_200_auch_bei_veralteter_analyse(self):
        db = MagicMock()
        db.ping.return_value = True
        # Analyse von 2020: /api/health wäre hier 503, /api/live nicht.
        db.get_latest_sentiment.return_value = {"timestamp": "2020-01-01T00:00:00+00:00"}
        body, code = self._aufruf(db)
        self.assertEqual(code, 200)
        self.assertEqual(body, {"status": "ok"})
        db.get_latest_sentiment.assert_not_called()

    def test_datenbank_antwortet_nicht_503(self):
        db = MagicMock()
        db.ping.return_value = False
        body, code = self._aufruf(db)
        self.assertEqual(code, 503)
        self.assertEqual(body, {"status": "unavailable"})

    def test_datenbank_nicht_erreichbar_503(self):
        with patch('database.get_database', side_effect=RuntimeError("Pool kaputt")), \
                patch.object(self.app_module, 'jsonify', MagicMock(side_effect=lambda body: body)):
            body, code = self.app_module.live_check()
        self.assertEqual(code, 503)
        self.assertEqual(body, {"status": "unavailable"})


class TestDatabasePing(unittest.TestCase):

    def _db_mit_cursor(self, cursor):
        from database import Database
        db = Database("postgresql://test")
        conn = MagicMock()
        conn.cursor.return_value = cursor
        db._connection_pool = MagicMock()
        db._connection_pool.getconn.return_value = conn
        return db

    def test_select_1_liefert_1_true(self):
        cursor = MagicMock()
        cursor.fetchone.return_value = (1,)
        db = self._db_mit_cursor(cursor)
        self.assertIs(db.ping(), True)
        cursor.execute.assert_called_once_with("SELECT 1;")

    def test_abfragefehler_false(self):
        cursor = MagicMock()
        cursor.execute.side_effect = RuntimeError("Verbindung weg")
        db = self._db_mit_cursor(cursor)
        self.assertIs(db.ping(), False)


if __name__ == '__main__':
    unittest.main(verbosity=2)
