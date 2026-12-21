# -*- coding: utf-8 -*-
"""Tests: Einstellungen-PUT ändert Anthropic-Client und Passwort-Hash über laufzeit, nicht über app."""

import ast
import glob
import os
import sys
import unittest
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
sys.path.insert(0, os.path.dirname(__file__))
from test_login_rate_limit import _install_flask_stub  # noqa: E402
import laufzeit  # noqa: E402

API_DIR = os.path.join(os.path.dirname(__file__), '..')


class _RoutenSammler:
    def __init__(self):
        self.routen = {}

    def route(self, pfad, methods=('GET',), **_):
        def decorator(f):
            for methode in methods:
                self.routen[(pfad, methode)] = f
            return f
        return decorator


class _FakeAnthropic:
    def __init__(self, api_key, timeout):
        self.api_key = api_key
        self.timeout = timeout


_WERKZEUG = SimpleNamespace(
    generate_password_hash=lambda pw: f"hash:{pw}",
    check_password_hash=lambda h, pw: h == f"hash:{pw}",
)


class TestEinstellungenUeberLaufzeit(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        if 'app' not in sys.modules:
            _install_flask_stub()
        os.environ['SECRET_KEY'] = 'test-secret-key-for-unit-tests'
        mock_db = MagicMock()
        mock_db.get_setting.return_value = None
        mock_db.get_active_feeds.return_value = []
        with patch('database.get_database', return_value=mock_db):
            import app  # noqa: F401
        cls.ext = sys.modules['moodlight_extensions']
        sammler = _RoutenSammler()
        cls.ext.register_moodlight_endpoints(sammler)
        cls.put = staticmethod(sammler.routen[('/api/moodlight/settings', 'PUT')])

    def _put(self, body):
        db = MagicMock()
        sitzung = MagicMock()
        sitzung.get = MagicMock(side_effect=lambda key, default=None: True if key == 'authenticated' else default)
        anfrage = MagicMock()
        anfrage.get_json = MagicMock(return_value=body)
        with patch.object(self.ext, 'request', anfrage), \
                patch.object(self.ext, 'session', sitzung), \
                patch.object(self.ext, 'jsonify', MagicMock(side_effect=lambda body: body)), \
                patch.object(self.ext, 'get_database', return_value=db), \
                patch.object(self.ext, 'get_background_worker', return_value=None), \
                patch.dict(sys.modules, {'anthropic': SimpleNamespace(Anthropic=_FakeAnthropic),
                                         'werkzeug.security': _WERKZEUG}):
            antwort = self.put()
        return antwort, db

    def test_neuer_api_schluessel_setzt_client_in_laufzeit(self):
        with patch.object(laufzeit, '_anthropic_client', None):
            antwort, db = self._put({'anthropic_api_key': ' neu '})
            client = laufzeit.anthropic_client()
        self.assertEqual(antwort['status'], 'success')
        self.assertIsInstance(client, _FakeAnthropic)
        self.assertEqual(client.api_key, 'neu')
        self.assertEqual(client.timeout, 45.0)
        db.set_setting.assert_called_once_with('anthropic_api_key', 'neu')

    def test_passwort_mit_richtigem_aktuellem_wird_gesetzt(self):
        with patch.object(laufzeit, '_admin_password_hash', 'hash:alt'):
            antwort, db = self._put({'admin_password': 'neu', 'current_password': 'alt'})
            neuer_hash = laufzeit.admin_password_hash()
        self.assertEqual(antwort['status'], 'success')
        self.assertEqual(neuer_hash, 'hash:neu')
        db.set_setting.assert_called_once_with('admin_password_hash', 'hash:neu')

    def test_passwort_mit_falschem_aktuellem_bleibt(self):
        with patch.object(laufzeit, '_admin_password_hash', 'hash:alt'):
            antwort, db = self._put({'admin_password': 'neu', 'current_password': 'falsch'})
            hash_danach = laufzeit.admin_password_hash()
        self.assertEqual(antwort[1], 403)
        self.assertEqual(hash_danach, 'hash:alt')
        db.set_setting.assert_not_called()

    def test_login_prueft_hash_aus_laufzeit(self):
        app = sys.modules['app']
        anfrage = MagicMock(method='POST', headers={}, remote_addr='192.0.2.1', args={}, form={'password': 'geheim'})
        app._login_attempts.clear()
        with patch.object(app, 'request', anfrage), \
                patch.object(app, 'session', MagicMock()), \
                patch.object(app, 'url_for', MagicMock(return_value='/dashboard')), \
                patch.object(app, 'redirect', MagicMock(return_value='weiter')), \
                patch.object(app, 'check_password_hash', _WERKZEUG.check_password_hash), \
                patch.object(laufzeit, '_admin_password_hash', 'hash:geheim'):
            self.assertEqual(app.login_page(), 'weiter')


class TestKeinImportVonApp(unittest.TestCase):

    def test_kein_modul_importiert_app(self):
        # Unter "python app.py" wäre ein solcher Import ein zweites App-Modul mit eigenem Worker.
        for pfad in glob.glob(os.path.join(API_DIR, '*.py')):
            if os.path.basename(pfad) == 'app.py':
                continue
            with open(pfad, encoding='utf-8') as f:
                baum = ast.parse(f.read())
            for knoten in ast.walk(baum):
                if isinstance(knoten, ast.Import):
                    namen = [a.name for a in knoten.names]
                elif isinstance(knoten, ast.ImportFrom):
                    namen = [knoten.module]
                else:
                    continue
                self.assertNotIn('app', namen, os.path.basename(pfad))


if __name__ == '__main__':
    unittest.main()
