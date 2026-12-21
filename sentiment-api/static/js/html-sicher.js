// Maskierung für HTML-Zusammenbauten im Admin-Backend; im Browser global, in Node per require.
(function (root) {
  var ERSATZ = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' };

  function escapeHtml(wert) {
    if (wert === null || wert === undefined) return '';
    return String(wert).replace(/[&<>"']/g, function (zeichen) { return ERSATZ[zeichen]; });
  }

  // Feed-Links stammen aus fremden Quellen, daher nur absolute http(s)-Adressen.
  function sichereUrl(wert) {
    if (typeof wert !== 'string' || wert === '') return null;
    try {
      var url = new URL(wert);
      return (url.protocol === 'http:' || url.protocol === 'https:') ? url.href : null;
    } catch (e) {
      return null;
    }
  }

  function htmlLink(url, text) {
    var href = sichereUrl(url);
    if (!href) return escapeHtml(text);
    return '<a href="' + escapeHtml(href) + '" target="_blank" rel="noopener noreferrer">' +
      escapeHtml(text) + '</a>';
  }

  var api = { escapeHtml: escapeHtml, sichereUrl: sichereUrl, htmlLink: htmlLink };
  if (typeof module !== 'undefined' && module.exports) {
    module.exports = api;
  } else {
    root.escapeHtml = escapeHtml;
    root.sichereUrl = sichereUrl;
    root.htmlLink = htmlLink;
  }
})(this);
