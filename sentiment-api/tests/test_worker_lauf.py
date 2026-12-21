# -*- coding: utf-8 -*-
"""Tests für den gemeinsamen Analyse- und Speicherlauf von Worker und manuellem Trigger."""

import os
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

import analysefehler  # noqa: E402

_HEADLINES = [{'headline': 'x', 'source': 'Feed', 'link': None, 'feed_id': 1}]
_ERGEBNIS = {
    "results": [{"headline": "x", "source": "Feed", "feed_id": 1, "sentiment": 0.4, "strength": "sehr positiv"}],
    "total_sentiment": 0.4,
    "statistics": {"analyzed_count": 1, "sentiment_distribution": {"sehr positiv": 1}},
}


class TestWorkerLauf(unittest.TestCase):

    def _worker(self, analyze):
        from background_worker import SentimentUpdateWorker
        return SentimentUpdateWorker(app=MagicMock(), analyze_function=analyze)

    def _db(self):
        db = MagicMock()
        db.get_active_feeds.return_value = [{'id': 1, 'name': 'Feed', 'url': 'https://example.test/rss'},
                                            {'id': 2, 'name': 'Feed 2', 'url': 'https://example.test/rss2'}]
        db.save_sentiment.return_value = 9
        return db

    def _mit(self, worker, db, headlines, aufruf):
        cache = MagicMock()
        with patch.object(worker, '_fetch_headlines', return_value=headlines), \
                patch('background_worker.get_database', return_value=db), \
                patch('background_worker.get_cache', return_value=cache):
            return aufruf(), cache

    def test_trigger_liefert_ergebnis_und_speichert_als_manual_trigger(self):
        worker = self._worker(MagicMock(return_value=_ERGEBNIS))
        db = self._db()
        ergebnis, cache = self._mit(worker, db, _HEADLINES, worker.trigger)

        self.assertEqual(sorted(ergebnis), ['category', 'duration_seconds', 'headlines_analyzed',
                                            'sentiment_score', 'source_count'])
        self.assertEqual(ergebnis['sentiment_score'], 0.4)
        self.assertEqual(ergebnis['category'], 'sehr positiv')
        self.assertEqual(ergebnis['headlines_analyzed'], 1)
        self.assertEqual(ergebnis['source_count'], 2)
        kwargs = db.save_sentiment.call_args.kwargs
        self.assertEqual(kwargs['metadata']['worker'], 'manual_trigger')
        self.assertEqual(kwargs['metadata']['sentiment_distribution'], {"sehr positiv": 1})
        self.assertEqual(kwargs['source_count'], 2)
        db.save_headlines.assert_called_once_with(sentiment_history_id=9, results=_ERGEBNIS['results'])
        cache.delete.assert_any_call('moodlight:current:v2')
        self.assertIsNone(worker.letzter_fehlschlag)

    def test_periodischer_lauf_speichert_als_background(self):
        worker = self._worker(MagicMock(return_value=_ERGEBNIS))
        db = self._db()
        grund, cache = self._mit(worker, db, _HEADLINES, worker._do_perform_update)

        self.assertIsNone(grund)
        kwargs = db.save_sentiment.call_args.kwargs
        self.assertEqual(kwargs['metadata']['worker'], 'background')
        self.assertEqual(kwargs['sentiment_score'], 0.4)
        self.assertEqual(kwargs['category'], 'sehr positiv')
        db.save_headlines.assert_called_once_with(sentiment_history_id=9, results=_ERGEBNIS['results'])
        cache.delete.assert_any_call('moodlight:current:v2')

    def test_trigger_ohne_schlagzeilen_meldet_bisherigen_text(self):
        worker = self._worker(MagicMock())
        with self.assertRaises(RuntimeError) as ctx:
            self._mit(worker, self._db(), [], worker.trigger)
        self.assertEqual(str(ctx.exception), "Keine Headlines von den Feeds erhalten")
        self.assertEqual(worker.letzter_fehlschlag["reason"], analysefehler.KEINE_SCHLAGZEILEN)

    def test_trigger_ohne_ergebnis_meldet_bisherigen_text(self):
        worker = self._worker(MagicMock(return_value=None))
        db = self._db()
        with self.assertRaises(RuntimeError) as ctx:
            self._mit(worker, db, _HEADLINES, worker.trigger)
        self.assertEqual(str(ctx.exception),
                         "Analyse lieferte kein verwertbares Ergebnis (Anthropic API-Fehler oder Teilparse)")
        db.save_sentiment.assert_not_called()

    def test_fehler_beim_speichern_der_schlagzeilen_bricht_nicht_ab(self):
        worker = self._worker(MagicMock(return_value=_ERGEBNIS))
        db = self._db()
        db.save_headlines.side_effect = Exception("kaputt")
        ergebnis, cache = self._mit(worker, db, _HEADLINES, worker.trigger)
        self.assertEqual(ergebnis['sentiment_score'], 0.4)
        cache.delete.assert_any_call('moodlight:current:v2')

    def test_periodischer_lauf_mit_db_fehler_liefert_sonstiges(self):
        worker = self._worker(MagicMock(return_value=_ERGEBNIS))
        db = self._db()
        db.save_sentiment.side_effect = Exception("DB weg")
        grund, _ = self._mit(worker, db, _HEADLINES, worker._do_perform_update)
        self.assertEqual(grund, analysefehler.SONSTIGES)
        self.assertEqual(worker.letzter_fehlschlag["reason"], analysefehler.SONSTIGES)


if __name__ == '__main__':
    unittest.main()
