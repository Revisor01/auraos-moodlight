# -*- coding: utf-8 -*-
"""Tests: Vorlagen verlinken eigene Seiten relativ, damit die API unter jedem Hostnamen läuft."""

import glob
import os
import re
import unittest

TEMPLATES = os.path.join(os.path.dirname(__file__), '..', 'templates')


class TestTemplateLinks(unittest.TestCase):

    def test_keine_absoluten_links(self):
        dateien = glob.glob(os.path.join(TEMPLATES, '*.html'))
        self.assertGreater(len(dateien), 0)
        for pfad in dateien:
            with open(pfad, encoding='utf-8') as f:
                treffer = re.findall(r'href="https?://[^"]*"', f.read())
            self.assertEqual(treffer, [], os.path.basename(pfad))


if __name__ == '__main__':
    unittest.main()
