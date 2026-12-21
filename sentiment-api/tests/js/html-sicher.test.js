// Tests der HTML-Maskierung im Admin-Backend; Aufruf: node --test tests/js/html-sicher.test.js
const test = require('node:test');
const assert = require('node:assert/strict');
const { escapeHtml, sichereUrl, htmlLink } = require('../../static/js/html-sicher.js');

test('escapeHtml maskiert alle fünf Sonderzeichen', () => {
  assert.equal(escapeHtml(`<a href="x" title='y'>&`), '&lt;a href=&quot;x&quot; title=&#39;y&#39;&gt;&amp;');
});

test('escapeHtml lässt normalen Text und Zahlen unverändert', () => {
  assert.equal(escapeHtml('Tagesschau – Inland'), 'Tagesschau – Inland');
  assert.equal(escapeHtml(0), '0');
  assert.equal(escapeHtml(42), '42');
  assert.equal(escapeHtml(null), '');
  assert.equal(escapeHtml(undefined), '');
});

test('verboten: escapeHtml lässt kein Attribut ausbrechen', () => {
  const html = '<span title="' + escapeHtml('x" onmouseover="alert(1)') + '">';
  assert.equal(html, '<span title="x&quot; onmouseover=&quot;alert(1)">');
});

test('verboten: sichereUrl weist Skript- und Datenadressen ab', () => {
  for (const url of [
    'javascript:alert(1)',
    'JaVaScRiPt:alert(1)',
    ' javascript:alert(1)',
    'java\tscript:alert(1)',
    'data:text/html,<script>alert(1)</script>',
    'vbscript:msgbox(1)',
    '/relativ/pfad',
    '//example.org/ohne-schema',
    '',
  ]) {
    assert.equal(sichereUrl(url), null, url);
  }
  assert.equal(sichereUrl(null), null);
  assert.equal(sichereUrl(undefined), null);
  assert.equal(sichereUrl(123), null);
});

test('erlaubt: sichereUrl lässt http- und https-Adressen durch', () => {
  assert.equal(sichereUrl('https://example.org/rss?x=1&y=2'), 'https://example.org/rss?x=1&y=2');
  assert.equal(sichereUrl('http://example.org/feed.xml'), 'http://example.org/feed.xml');
});

test('verboten: htmlLink baut aus javascript-Adressen keinen Link', () => {
  assert.equal(htmlLink('javascript:alert(1)', '<b>Titel</b>'), '&lt;b&gt;Titel&lt;/b&gt;');
  assert.equal(htmlLink(null, 'Titel'), 'Titel');
});

test('verboten: htmlLink lässt Anführungszeichen in der Adresse nicht ausbrechen', () => {
  assert.equal(
    htmlLink('https://x.example/" onmouseover="alert(1)', 'T'),
    '<a href="https://x.example/%22%20onmouseover=%22alert(1)" target="_blank" rel="noopener noreferrer">T</a>'
  );
});

test('erlaubt: htmlLink verlinkt https-Adressen mit maskiertem Text', () => {
  assert.equal(
    htmlLink('https://example.org/a?b=1&c=2', 'A & B'),
    '<a href="https://example.org/a?b=1&amp;c=2" target="_blank" rel="noopener noreferrer">A &amp; B</a>'
  );
});
