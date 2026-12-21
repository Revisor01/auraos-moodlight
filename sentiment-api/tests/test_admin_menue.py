# -*- coding: utf-8 -*-
"""Tests: Menüknopf der Verwaltung am Handy ist zugänglich und kommt ohne Inline-Handler aus."""

import os
import re
import unittest
from html.parser import HTMLParser

DASHBOARD = os.path.join(os.path.dirname(__file__), '..', 'templates', 'dashboard.html')


class _Sammler(HTMLParser):
    def __init__(self):
        super().__init__()
        self.elemente = []
        self.ids = set()
        self._im_knopf = False
        self.knopf_text = ''
        self.skripte = []

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        self.elemente.append((tag, a))
        if a.get('id'):
            self.ids.add(a['id'])
        if a.get('id') == 'menueKnopf':
            self._im_knopf = True
        if tag == 'script':
            self.skripte.append([a, ''])

    def handle_endtag(self, tag):
        if tag == 'button':
            self._im_knopf = False

    def handle_data(self, data):
        if self._im_knopf:
            self.knopf_text += data
        if self.lasttag == 'script' and self.skripte:
            self.skripte[-1][1] += data


class TestAdminMenue(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        with open(DASHBOARD, encoding='utf-8') as f:
            cls.html = f.read()
        cls.sammler = _Sammler()
        cls.sammler.feed(cls.html)

    def _knopf(self):
        treffer = [a for tag, a in self.sammler.elemente if a.get('id') == 'menueKnopf']
        self.assertEqual(len(treffer), 1)
        return treffer[0]

    def test_knopf_ist_echter_button_mit_zustand_und_ziel(self):
        tags = [tag for tag, a in self.sammler.elemente if a.get('id') == 'menueKnopf']
        self.assertEqual(tags, ['button'])
        knopf = self._knopf()
        self.assertEqual(knopf.get('type'), 'button')
        self.assertEqual(knopf.get('aria-expanded'), 'false')
        self.assertEqual(knopf.get('aria-controls'), 'hauptmenue')
        self.assertIn('hauptmenue', self.sammler.ids)

    def test_knopf_hat_text_menue_fuer_screenreader(self):
        self._knopf()
        self.assertEqual(self.sammler.knopf_text.split(), ['Menü'])

    def test_menue_enthaelt_alle_bereiche_und_abmelden(self):
        start = self.html.index('id="hauptmenue"')
        ende = self.html.index('</header>')
        menue = self.html[start:ende]
        bereiche = re.findall(r'data-tab="([a-z]+)"', menue)
        self.assertEqual(bereiche, ['uebersicht', 'schlagzeilen', 'feeds', 'trends', 'einstellungen'])
        self.assertIn('href="/logout"', menue)

    def test_menue_skript_steht_im_skript_mit_nonce(self):
        mit_menue = [a for a, inhalt in self.sammler.skripte if "getElementById('menueKnopf')" in inhalt]
        self.assertEqual(len(mit_menue), 1)
        self.assertEqual(mit_menue[0].get('nonce'), '{{ csp_nonce }}')

    def test_keine_inline_handler_im_kopf(self):
        kopf = self.html[self.html.index('<header'):self.html.index('</header>')]
        self.assertEqual(re.findall(r'\son[a-z]+\s*=', kopf), [])


if __name__ == '__main__':
    unittest.main()
