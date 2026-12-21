# -*- coding: utf-8 -*-
"""Tests: Sicherheitsheader und Skript-Nonce der Admin-Seiten, JSON-Antworten unverändert."""

import json
import os
import re
import subprocess
import sys
import unittest
from html.parser import HTMLParser

HIER = os.path.dirname(os.path.abspath(__file__))
API_DIR = os.path.join(HIER, '..')
sys.path.insert(0, API_DIR)

from sicherheitsheader import content_security_policy, sicherheitsheader  # noqa: E402

# Eigener Prozess mit echtem Flask: andere Tests ersetzen das Modul flask durch einen Stub.
_ECHTES_FLASK = r'''
import json, sys
sys.path.insert(0, sys.argv[1])
from flask import Flask, jsonify, render_template
from sicherheitsheader import registriere_sicherheitsheader

app = Flask('app', root_path=sys.argv[1])
registriere_sicherheitsheader(app)

@app.route('/seite/<name>')
def seite(name):
    return render_template(name + '.html', error=None)

@app.route('/json')
def daten():
    return jsonify({"status": "success", "sentiment": 0.1})

client = app.test_client()
ergebnis = {}
for name in ('dashboard', 'feeds', 'login'):
    r = client.get('/seite/' + name)
    ergebnis[name] = {"status": r.status_code, "header": dict(r.headers), "html": r.get_data(as_text=True)}
r = client.get('/json')
ergebnis['json'] = {"status": r.status_code, "header": dict(r.headers), "body": r.get_data(as_text=True)}
r = client.get('/static/js/html-sicher.js')
ergebnis['static'] = {"status": r.status_code, "header": dict(r.headers)}
print(json.dumps(ergebnis))
'''



class _SkriptSammler(HTMLParser):
    def __init__(self):
        super().__init__()
        self.nonces = []

    def handle_starttag(self, tag, attrs):
        if tag == 'script':
            self.nonces.append(dict(attrs).get('nonce'))


def _skript_nonces(html: str) -> list:
    sammler = _SkriptSammler()
    sammler.feed(html)
    return sammler.nonces


class TestCspText(unittest.TestCase):

    def test_csp_mit_nonce(self):
        self.assertEqual(
            content_security_policy('abc123'),
            "default-src 'self'; script-src 'nonce-abc123'; style-src 'self' 'unsafe-inline'; "
            "img-src 'self' data:; connect-src 'self'; object-src 'none'; base-uri 'none'; "
            "form-action 'self'; frame-ancestors 'none'",
        )

    def test_verboten_ohne_nonce_keine_skripte(self):
        self.assertIn("script-src 'none'", content_security_policy(None))

    def test_html_bekommt_alle_header(self):
        self.assertEqual(sicherheitsheader('text/html', 'n'), {
            'Content-Security-Policy': content_security_policy('n'),
            'X-Content-Type-Options': 'nosniff',
            'X-Frame-Options': 'DENY',
        })

    def test_json_und_firmware_bleiben_ohne_header(self):
        self.assertEqual(sicherheitsheader('application/json', 'n'), {})
        self.assertEqual(sicherheitsheader('application/octet-stream', 'n'), {})


class TestCspMitEchtemFlask(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        lauf = subprocess.run(
            [sys.executable, '-c', _ECHTES_FLASK, API_DIR],
            capture_output=True, text=True, timeout=60, check=False,
        )
        if lauf.returncode != 0:
            raise AssertionError(lauf.stderr)
        cls.ergebnis = json.loads(lauf.stdout)

    def _nonce(self, name):
        csp = self.ergebnis[name]['header']['Content-Security-Policy']
        treffer = re.search(r"script-src 'nonce-([A-Za-z0-9_-]{22})'", csp)
        self.assertIsNotNone(treffer, csp)
        return treffer.group(1)

    def test_jede_seite_hat_header_und_eigene_nonce(self):
        nonces = set()
        for name in ('dashboard', 'feeds', 'login'):
            seite = self.ergebnis[name]
            self.assertEqual(seite['status'], 200)
            self.assertEqual(seite['header']['X-Content-Type-Options'], 'nosniff')
            self.assertEqual(seite['header']['X-Frame-Options'], 'DENY')
            nonces.add(self._nonce(name))
        self.assertEqual(len(nonces), 3)

    def test_erlaubt_jedes_skript_traegt_die_nonce_der_antwort(self):
        for name, anzahl in (('dashboard', 2), ('feeds', 2), ('login', 0)):
            html = self.ergebnis[name]['html']
            nonces = _skript_nonces(html)
            self.assertEqual(len(nonces), anzahl, name)
            for nonce in nonces:
                self.assertEqual(nonce, self._nonce(name))

    def test_verboten_keine_inline_handler_und_javascript_links(self):
        for name in ('dashboard', 'feeds', 'login'):
            html = self.ergebnis[name]['html']
            self.assertEqual(re.findall(r'\son[a-z]+\s*=', html), [], name)
            self.assertNotIn('javascript:', html.lower(), name)

    def test_json_antwort_unveraendert(self):
        antwort = self.ergebnis['json']
        self.assertEqual(antwort['status'], 200)
        self.assertEqual(json.loads(antwort['body']), {"status": "success", "sentiment": 0.1})
        for name in ('Content-Security-Policy', 'X-Content-Type-Options', 'X-Frame-Options'):
            self.assertNotIn(name, antwort['header'])

    def test_hilfsskript_wird_ausgeliefert(self):
        self.assertEqual(self.ergebnis['static']['status'], 200)
        self.assertTrue(self.ergebnis['static']['header']['Content-Type'].startswith('text/javascript'))


if __name__ == '__main__':
    unittest.main(verbosity=2)
