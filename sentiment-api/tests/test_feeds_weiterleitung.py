# -*- coding: utf-8 -*-
"""Tests: die alte Adresse /feeds führt angemeldet zum Feed-Bereich des Dashboards, abgemeldet zur Anmeldung."""

import os
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
sys.path.insert(0, os.path.dirname(__file__))

sys.modules.setdefault('psycopg2', MagicMock())
sys.modules.setdefault('psycopg2.extras', MagicMock())
sys.modules.setdefault('psycopg2.pool', MagicMock())
sys.modules.setdefault('redis', MagicMock())
sys.modules.setdefault('feedparser', MagicMock())
sys.modules.setdefault('requests', MagicMock())

from test_login_rate_limit import _install_flask_stub  # noqa: E402


def _url_for(name):
    return {'dashboard': '/dashboard', 'login_page': '/login'}[name]


class TestFeedsWeiterleitung(unittest.TestCase):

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

    def _aufruf(self, sitzung):
        umleiten = MagicMock(side_effect=lambda ziel: ('umgeleitet', ziel))
        with patch.object(self.app_module, 'session', sitzung), \
             patch.object(self.app_module, 'redirect', umleiten), \
             patch.object(self.app_module, 'url_for', side_effect=_url_for):
            return self.app_module.feed_management()

    def test_angemeldet_zum_feedbereich(self):
        self.assertEqual(self._aufruf({'authenticated': True}), ('umgeleitet', '/dashboard#feeds'))

    def test_abgemeldet_zur_anmeldung(self):
        self.assertEqual(self._aufruf({}), ('umgeleitet', '/login'))


if __name__ == '__main__':
    unittest.main()
