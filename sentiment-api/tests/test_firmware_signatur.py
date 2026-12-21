# -*- coding: utf-8 -*-
"""Tests: der Firmware-Spiegel übernimmt die Release-Signatur und liefert sie an die Lampen aus."""

import base64
import json
import os
import shutil
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

sys.modules.setdefault('psycopg2', MagicMock())
sys.modules.setdefault('psycopg2.extras', MagicMock())
sys.modules.setdefault('psycopg2.pool', MagicMock())
sys.modules.setdefault('redis', MagicMock())

import firmware_mirror  # noqa: E402

VERSION = '9.99'
FIRMWARE = b'\xe9' + b'\x00' * 2047
# Mit openssl dgst -sha256 -sign erzeugte DER-Signatur, 72 Byte.
SIGNATUR = base64.b64decode(
    'MEYCIQCj/cFI5MtSpLFBqop1NUX+YFjTs02zn6QHvC2bHPV6GwIhAJecFKjKe85Bwt8+6A268XV7RglBmj9s4wPmMximiDSR'
)
ALTE_FELDER_MIT_UPDATE = {
    'update_available', 'current', 'latest', 'release_url',
    'firmware_url', 'firmware_size', 'firmware_sha256', 'ui_url', 'ui_size',
}


class _Antwort:
    def __init__(self, status_code=200, body=b'', payload=None):
        self.status_code = status_code
        self._body = body
        self._payload = payload

    def json(self):
        return self._payload

    def iter_content(self, chunk_size=1):
        for i in range(0, len(self._body), chunk_size):
            yield self._body[i:i + chunk_size]

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        return False


class _App:
    def __init__(self):
        self.routen = {}

    def route(self, pfad, methods=None):
        def decorator(f):
            self.routen[(pfad, (methods or ['GET'])[0])] = f
            return f
        return decorator


class FirmwareSignaturTest(unittest.TestCase):

    def setUp(self):
        self.verzeichnis = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.verzeichnis, ignore_errors=True)

        self.db = MagicMock()
        self.einstellungen = {}
        self.db.get_setting.side_effect = lambda k: self.einstellungen.get(k)
        self.db.set_setting.side_effect = lambda k, v: self.einstellungen.__setitem__(k, v)

        self.request = MagicMock()
        self.assets = {}

        class _RequestException(Exception):
            pass

        def _get(url, **kwargs):
            if url.startswith('https://api.github.com/'):
                return _Antwort(payload={
                    'tag_name': f'v{VERSION}',
                    'html_url': 'https://example.invalid/release',
                    'published_at': '2026-12-21T00:00:00Z',
                    'assets': [{'name': name, 'browser_download_url': f'asset://{name}'}
                               for name in self.assets],
                })
            return _Antwort(body=self.assets[url[len('asset://'):]])

        self.http = types.SimpleNamespace(get=_get, RequestException=_RequestException)

        erweiterungen = types.ModuleType('moodlight_extensions')
        erweiterungen.api_login_required = lambda f: f

        for ziel in (
            patch.object(firmware_mirror, 'MIRROR_DIR', self.verzeichnis),
            patch.object(firmware_mirror, 'SYNC_TOKEN', 'geheim'),
            patch.object(firmware_mirror, 'get_database', return_value=self.db),
            patch.object(firmware_mirror, 'jsonify', side_effect=lambda d: d),
            patch.object(firmware_mirror, 'request', self.request),
            patch.object(firmware_mirror, 'http_requests', self.http),
            patch.dict(sys.modules, {'moodlight_extensions': erweiterungen}),
        ):
            ziel.start()
            self.addCleanup(ziel.stop)

        self.app = _App()
        firmware_mirror.register_firmware_endpoints(self.app)

    def _route(self, pfad, methode='GET'):
        return self.app.routen[(pfad, methode)]

    def _sync(self):
        self.request.headers = {'X-Sync-Token': 'geheim'}
        self.request.get_json.return_value = {'version': VERSION}
        return self._route('/api/firmware/sync', 'POST')()

    def _latest(self, current='9.1'):
        self.request.args = {'current': current}
        return self._route('/api/firmware/latest')()

    def _meta(self):
        return json.loads((self.verzeichnis / VERSION / 'release.json').read_text())

    def _assets(self, signatur=SIGNATUR):
        self.assets = {
            f'Firmware-{VERSION}-AuraOS.bin': FIRMWARE,
            f'UI-{VERSION}-AuraOS.tgz': b'ui-archiv',
        }
        if signatur is not None:
            self.assets[f'Firmware-{VERSION}-AuraOS.bin.sig'] = signatur

    # --- Spiegeln ---

    def test_signatur_wird_mitgespiegelt(self):
        self._assets()
        body, status = self._sync()
        self.assertEqual(status, 200)
        self.assertIs(body['signed'], True)
        self.assertEqual(self._meta()['firmware']['signature'],
                         base64.b64encode(SIGNATUR).decode('ascii'))
        sig_datei = self.verzeichnis / VERSION / f'Firmware-{VERSION}-AuraOS.bin.sig'
        self.assertEqual(sig_datei.read_bytes(), SIGNATUR)

    def test_release_ohne_signatur_bleibt_spiegelbar(self):
        self._assets(signatur=None)
        body, status = self._sync()
        self.assertEqual(status, 200)
        self.assertIs(body['signed'], False)
        self.assertIsNone(self._meta()['firmware']['signature'])

    def test_zu_grosse_signatur_wird_abgelehnt(self):
        self._assets(signatur=b'\x30' * 513)
        body, status = self._sync()
        self.assertEqual(status, 502)
        self.assertEqual(body['message'], 'Signatur konnte nicht gespiegelt werden')
        self.assertFalse((self.verzeichnis / VERSION / 'release.json').exists())

    def test_signatur_mit_512_byte_wird_angenommen(self):
        self._assets(signatur=b'\x30' * 512)
        _, status = self._sync()
        self.assertEqual(status, 200)

    def test_erneuter_sync_ohne_signatur_entfernt_alte_signatur(self):
        self._assets()
        self._sync()
        self._assets(signatur=None)
        self._sync()
        self.assertFalse((self.verzeichnis / VERSION / f'Firmware-{VERSION}-AuraOS.bin.sig').exists())
        self.assertIsNone(self._meta()['firmware']['signature'])

    # --- Auslieferung an die Lampe ---

    def test_latest_liefert_signatur_zusaetzlich(self):
        self._assets()
        self._sync()
        self.einstellungen[firmware_mirror.KEY_RELEASED] = VERSION
        body, status = self._latest()
        self.assertEqual(status, 200)
        self.assertEqual(set(body), ALTE_FELDER_MIT_UPDATE | {'firmware_signature'})
        self.assertEqual(body['firmware_signature'], base64.b64encode(SIGNATUR).decode('ascii'))
        self.assertEqual(body['firmware_url'], f'/api/firmware/download/{VERSION}/firmware')
        self.assertEqual(body['firmware_size'], len(FIRMWARE))

    def test_latest_ohne_signatur_hat_die_alte_form(self):
        self._assets(signatur=None)
        self._sync()
        self.einstellungen[firmware_mirror.KEY_RELEASED] = VERSION
        body, _ = self._latest()
        self.assertEqual(set(body), ALTE_FELDER_MIT_UPDATE)

    def test_latest_ohne_update_nennt_keine_signatur(self):
        self._assets()
        self._sync()
        self.einstellungen[firmware_mirror.KEY_RELEASED] = VERSION
        body, _ = self._latest(current=VERSION)
        self.assertIs(body['update_available'], False)
        self.assertNotIn('firmware_signature', body)

    def test_alter_spiegel_ohne_signaturfeld_bleibt_lesbar(self):
        self._assets()
        self._sync()
        meta = self._meta()
        del meta['firmware']['signature']
        (self.verzeichnis / VERSION / 'release.json').write_text(json.dumps(meta))
        self.einstellungen[firmware_mirror.KEY_RELEASED] = VERSION
        body, _ = self._latest()
        self.assertEqual(set(body), ALTE_FELDER_MIT_UPDATE)
        liste, _ = self._route('/api/firmware/mirrored')()
        self.assertIs(liste['versions'][0]['signed'], False)

    # --- Admin-Liste ---

    def test_mirrored_zeigt_ob_signiert(self):
        self._assets()
        self._sync()
        body, status = self._route('/api/firmware/mirrored')()
        self.assertEqual(status, 200)
        self.assertIs(body['versions'][0]['signed'], True)

        self._assets(signatur=None)
        self._sync()
        body, _ = self._route('/api/firmware/mirrored')()
        self.assertIs(body['versions'][0]['signed'], False)

    def test_freigabe_unsignierter_version_bleibt_erlaubt(self):
        self._assets(signatur=None)
        self._sync()
        self.request.get_json.return_value = {'version': VERSION}
        body, status = self._route('/api/firmware/release', 'POST')()
        self.assertEqual(status, 200)
        self.assertEqual(body['released'], VERSION)

    # --- Eingaben von außen: keine Pfade außerhalb des Spiegels, keine internen Fehlertexte ---

    def test_verboten_version_mit_zeilenumbruch(self):
        with self.assertRaises(ValueError):
            firmware_mirror._mirror_paths('9.99\n')

    def test_verboten_ueberlange_version(self):
        self.assertIsNone(firmware_mirror._parse_version('1' * 5 + '.1'))
        with self.assertRaises(ValueError):
            firmware_mirror._mirror_paths('1' * 5000 + '.1')

    def test_verboten_pfad_ausserhalb_des_spiegels(self):
        with self.assertRaises(ValueError):
            firmware_mirror._mirror_paths('../9.99')
        self.assertIsNone(firmware_mirror._read_meta('../9.99'))

    def test_erlaubt_gueltige_version_liegt_im_spiegel(self):
        pfade = firmware_mirror._mirror_paths(VERSION)
        self.assertEqual(pfade['dir'], self.verzeichnis / VERSION)

    def test_downloadfehler_nennt_keine_details(self):
        self._assets()
        fehler = self.http.RequestException

        def _get(url, **kwargs):
            if url.startswith('asset://'):
                raise fehler('Verbindung zu intern.example:8443 abgelehnt')
            return _Antwort(payload={
                'tag_name': f'v{VERSION}',
                'assets': [{'name': n, 'browser_download_url': f'asset://{n}'} for n in self.assets],
            })

        self.http.get = _get
        body, status = self._sync()
        self.assertEqual(status, 502)
        self.assertEqual(body['message'], 'Firmware konnte nicht gespiegelt werden')


if __name__ == '__main__':
    unittest.main(verbosity=2)
