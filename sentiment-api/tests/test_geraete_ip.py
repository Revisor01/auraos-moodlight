# -*- coding: utf-8 -*-
"""Tests: das Geräte-Tracking speichert die Adresse der Lampe, nicht die des Proxys."""

import os
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

sys.modules.setdefault('psycopg2', MagicMock())
sys.modules.setdefault('psycopg2.extras', MagicMock())
sys.modules.setdefault('psycopg2.pool', MagicMock())
sys.modules.setdefault('redis', MagicMock())
sys.modules.setdefault('feedparser', MagicMock())
sys.modules.setdefault('requests', MagicMock())
sys.modules.setdefault('anthropic', MagicMock())

import moodlight_extensions as ext  # noqa: E402
from client_ip import ermittle_client_ip  # noqa: E402

PROXY = '192.0.2.1'


def _anfrage(headers):
    anfrage = MagicMock()
    anfrage.remote_addr = PROXY
    anfrage.headers = headers
    return anfrage


class _RoutenSammler:
    def __init__(self):
        self.routen = {}

    def route(self, pfad, methods=('GET',)):
        def decorator(f):
            for methode in methods:
                self.routen[(pfad, methode)] = f
            return f
        return decorator


class TestErmittleClientIp(unittest.TestCase):

    def test_erlaubt_gueltige_x_real_ip(self):
        self.assertEqual(ermittle_client_ip(_anfrage({'X-Real-IP': '203.0.113.7'})), '203.0.113.7')
        self.assertEqual(ermittle_client_ip(_anfrage({'X-Real-IP': ' 2001:db8::1 '})), '2001:db8::1')

    def test_verboten_fehlender_oder_ungueltiger_header_ergibt_remote_addr(self):
        for headers in ({}, {'X-Real-IP': ''}, {'X-Real-IP': 'kein-ip, 1.2.3.4'}):
            self.assertEqual(ermittle_client_ip(_anfrage(headers)), PROXY)

    def test_ohne_remote_addr_unknown(self):
        anfrage = _anfrage({})
        anfrage.remote_addr = None
        self.assertEqual(ermittle_client_ip(anfrage), 'unknown')


class TestGeraeteTracking(unittest.TestCase):

    def setUp(self):
        sammler = _RoutenSammler()
        ext.register_moodlight_endpoints(sammler)
        self.current = sammler.routen[('/api/moodlight/current', 'GET')]
        self.db = MagicMock()
        cache = MagicMock()
        cache.get.return_value = {"status": "success", "led_index": 2}
        self.patches = [
            patch.object(ext, 'jsonify', MagicMock(side_effect=lambda daten: daten)),
            patch.object(ext, 'get_database', MagicMock(return_value=self.db)),
            patch.object(ext, 'get_cache', MagicMock(return_value=cache)),
        ]
        for p in self.patches:
            p.start()

    def tearDown(self):
        for p in self.patches:
            p.stop()

    def _abruf(self, headers):
        with patch.object(ext, 'request', _anfrage(headers)):
            return self.current()

    def test_erlaubt_adresse_der_lampe_aus_x_real_ip(self):
        antwort = self._abruf({'X-Device-ID': 'lampe-1', 'X-Real-IP': '203.0.113.7'})
        self.assertEqual(antwort, {"status": "success", "led_index": 2})
        self.db.register_device.assert_called_once_with(
            device_id='lampe-1', device_name=None, firmware_version=None, ip_address='203.0.113.7')

    def test_verboten_gefaelschter_header_faellt_auf_remote_addr_zurueck(self):
        self._abruf({'X-Device-ID': 'lampe-1', 'X-Real-IP': '<script>'})
        self.assertEqual(self.db.register_device.call_args.kwargs['ip_address'], PROXY)


if __name__ == '__main__':
    unittest.main(verbosity=2)
