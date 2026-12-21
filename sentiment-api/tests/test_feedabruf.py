# -*- coding: utf-8 -*-
"""Tests für den gemeinsamen Feed-Abruf und seine Nutzung in /api/news und im Worker."""

import os
import sys
import unittest
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
sys.path.insert(0, os.path.dirname(__file__))

import feedabruf  # noqa: E402


class _Timeout(Exception):
    pass


class _RequestException(Exception):
    pass


# Echte Ausnahmeklassen, weil andere Testmodule requests global durch einen MagicMock ersetzen.
_Ausnahmen = SimpleNamespace(Timeout=_Timeout, RequestException=_RequestException)


def _requests(get):
    return SimpleNamespace(get=get, exceptions=_Ausnahmen)


def _feed(titel, bozo=False):
    eintraege = [SimpleNamespace(title=t, link=l) for t, l in titel]
    return SimpleNamespace(bozo=bozo, bozo_exception=ValueError("kaputt") if bozo else None, entries=eintraege)


class TestSchlagzeilenHolen(unittest.TestCase):

    def _holen(self, get, feed=None, anzahl=2):
        parser = SimpleNamespace(parse=MagicMock(return_value=feed))
        with patch.object(feedabruf, 'requests', _requests(get)), \
                patch.object(feedabruf, 'feedparser', parser):
            return feedabruf.schlagzeilen_holen('Quelle', 'https://example.test/rss', anzahl, 'Agent/1')

    def test_erste_nichtleere_titel_bis_zur_anzahl(self):
        get = MagicMock(return_value=MagicMock(content=b''))
        feed = _feed([(' Erste ', 'https://example.test/1'), ('  ', 'https://example.test/x'),
                      ('Zweite', None), ('Dritte', 'https://example.test/3')])
        eintraege, grund = self._holen(get, feed)
        self.assertIsNone(grund)
        self.assertEqual(eintraege, [('Erste', 'https://example.test/1'), ('Zweite', None)])
        self.assertEqual(get.call_args.kwargs, {'timeout': 10, 'headers': {'User-Agent': 'Agent/1'}})

    def test_timeout(self):
        self.assertEqual(self._holen(MagicMock(side_effect=_Timeout())), ([], feedabruf.TIMEOUT))

    def test_abruffehler(self):
        self.assertEqual(self._holen(MagicMock(side_effect=_RequestException())), ([], feedabruf.ABRUFFEHLER))

    def test_formatfehler(self):
        get = MagicMock(return_value=MagicMock(content=b''))
        self.assertEqual(self._holen(get, _feed([('A', None)], bozo=True)), ([], feedabruf.FORMATFEHLER))

    def test_unerwarteter_fehler(self):
        self.assertEqual(self._holen(MagicMock(side_effect=KeyError('x'))), ([], feedabruf.FEHLER))


class TestNewsFeedForm(unittest.TestCase):
    """/api/news erwartet weiter (Quelle, Einträge, Überspringgrund, Fehler)."""

    @classmethod
    def setUpClass(cls):
        from test_headlines_cap import _install_flask_stub
        if 'app' not in sys.modules:
            _install_flask_stub()
        os.environ['SECRET_KEY'] = 'test-secret-key-for-unit-tests'
        mock_db = MagicMock()
        mock_db.get_setting.return_value = None
        mock_db.get_active_feeds.return_value = []
        with patch('database.get_database', return_value=mock_db):
            import app as app_module
        cls.app = app_module

    def _form(self, rueckgabe):
        with patch.object(feedabruf, 'schlagzeilen_holen', return_value=rueckgabe) as holen:
            ergebnis = self.app._fetch_single_feed_for_news('Quelle', 'https://example.test/rss', 3)
        self.assertEqual(holen.call_args.args, ('Quelle', 'https://example.test/rss', 3, 'WorldMoodAnalyzer/1.0'))
        return ergebnis

    def test_erfolg(self):
        self.assertEqual(self._form(([('A', None)], None)), ('Quelle', [('A', None)], None, None))

    def test_uebersprungen(self):
        self.assertEqual(self._form(([], feedabruf.TIMEOUT)), ('Quelle', [], 'Timeout', None))

    def test_unerwarteter_fehler_landet_in_errors(self):
        self.assertEqual(self._form(([], feedabruf.FEHLER)), ('Quelle', [], None, 'Fehler bei Quelle'))


class TestWorkerFeedStatus(unittest.TestCase):

    def test_status_je_feed_und_doppelte_links_einmal(self):
        from background_worker import SentimentUpdateWorker
        worker = SentimentUpdateWorker(app=MagicMock(), analyze_function=MagicMock())
        worker.headlines_per_source = 2
        db = MagicMock()
        db.get_active_feeds.return_value = [
            {'id': 1, 'name': 'Eins', 'url': 'https://example.test/1'},
            {'id': 2, 'name': 'Zwei', 'url': 'https://example.test/2'},
            {'id': 3, 'name': 'Drei', 'url': 'https://example.test/3'},
        ]
        antworten = {
            'Eins': ([('A', 'https://example.test/a'), ('B', None)], None),
            'Zwei': ([('A anders', 'https://example.test/a')], None),
            'Drei': ([], feedabruf.TIMEOUT),
        }
        with patch('background_worker.get_database', return_value=db), \
                patch.object(feedabruf, 'schlagzeilen_holen',
                             side_effect=lambda q, u, n, ua: antworten[q]) as holen:
            headlines = worker._fetch_headlines()

        self.assertEqual(headlines, [
            {'headline': 'A', 'source': 'Eins', 'link': 'https://example.test/a', 'feed_id': 1},
            {'headline': 'B', 'source': 'Eins', 'link': None, 'feed_id': 1},
        ])
        self.assertEqual(sorted(c.args for c in holen.call_args_list), [
            ('Drei', 'https://example.test/3', 2, 'WorldMoodAnalyzer/2.0'),
            ('Eins', 'https://example.test/1', 2, 'WorldMoodAnalyzer/2.0'),
            ('Zwei', 'https://example.test/2', 2, 'WorldMoodAnalyzer/2.0'),
        ])
        db.update_feed_fetch_status.assert_any_call(1, success=True)
        db.update_feed_fetch_status.assert_any_call(2, success=True)
        db.update_feed_fetch_status.assert_any_call(3, success=False)
        self.assertEqual(db.update_feed_fetch_status.call_count, 3)


if __name__ == '__main__':
    unittest.main()
