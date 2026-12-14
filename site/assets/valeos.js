/* ValeOS website. One script for the pages.
 *
 * The feed is the same file the updater reads. The version, the downloads and
 * the changelog all come from it, so no page holds a version of its own.
 */
'use strict';

var FEED_URL = 'data/feed.json';

function make(tag, className, text) {
  var node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined && text !== null) node.textContent = text;
  return node;
}

function humanSize(bytes) {
  var units = ['bytes', 'KiB', 'MiB', 'GiB', 'TiB'];
  var value = bytes;
  var unit = 0;
  while (value >= 1024 && unit < units.length - 1) {
    value = value / 1024;
    unit += 1;
  }
  if (unit === 0) return bytes + ' bytes';
  return value.toFixed(1) + ' ' + units[unit] + ' (' + bytes + ' bytes)';
}

function showVersion(feed) {
  var nodes = document.querySelectorAll('[data-version]');
  for (var i = 0; i < nodes.length; i += 1) {
    nodes[i].textContent = feed.version;
  }
  var latest = feed.releases && feed.releases[0];
  var state = document.querySelectorAll('[data-release-state]');
  for (var j = 0; j < state.length; j += 1) {
    state[j].textContent = latest ? 'release ' + latest.version : 'no release yet';
  }
  var isoName = latest && latest.iso ? latest.iso.name : 'valeos-' + feed.version + '-amd64.iso';
  var names = document.querySelectorAll('[data-iso-name]');
  for (var k = 0; k < names.length; k += 1) {
    names[k].textContent = isoName;
  }
}

function fail(message) {
  var errors = document.querySelectorAll('[data-feed-error]');
  for (var i = 0; i < errors.length; i += 1) {
    errors[i].classList.remove('hidden');
    var reason = errors[i].querySelector('[data-feed-reason]');
    if (reason) reason.textContent = message;
  }
}

function renderDownloads(feed) {
  var box = document.getElementById('latest-release');
  if (!box) return;
  var release = feed.releases && feed.releases[0];
  if (!release) {
    box.appendChild(
      make('div', 'empty',
        'No ValeOS release has been published yet. The ISO is built by CI; '
        + 'the release appears here when the tag is published.')
    );
    return;
  }
  var iso = release.iso;
  var rows = make('dl', 'kv');
  function row(label, value, extraClass) {
    var wrapper = make('div');
    wrapper.appendChild(make('dt', null, label));
    wrapper.appendChild(make('dd', extraClass, value));
    rows.appendChild(wrapper);
  }
  row('Version', release.version);
  row('Published', release.date);
  row('File', iso.name);
  row('Size', humanSize(iso.size));
  row('sha256', iso.sha256, 'hash');
  box.appendChild(rows);

  var actions = make('div', 'actions');
  var download = make('a', 'btn', 'Download the ISO');
  download.href = iso.url;
  actions.appendChild(download);
  var page = make('a', 'btn ghost', 'Release notes');
  page.href = release.url;
  actions.appendChild(page);
  box.appendChild(actions);

  var note = make('p', null,
    'The ISO is served by the GitHub release. The link needs a GitHub account '
    + 'with access to the repository while the repository is private.');
  note.style.marginTop = '18px';
  box.appendChild(note);
}

function renderChangelog(feed) {
  var list = document.getElementById('changelog');
  if (!list) return;
  if (!feed.releases || feed.releases.length === 0) {
    list.appendChild(
      make('div', 'empty', 'No release notes yet. They appear with the first release.')
    );
    return;
  }
  feed.releases.forEach(function (release) {
    var article = make('article', 'release');
    var head = make('div', 'release-head');
    head.appendChild(make('span', 'ver', release.version));
    head.appendChild(make('span', 'date', release.date));
    var link = make('a', 'date', 'release page');
    link.href = release.url;
    head.appendChild(link);
    article.appendChild(head);

    var notes = make('div', 'notes');
    var paragraphs = (release.notes || '').split(/\n{2,}/);
    paragraphs.forEach(function (paragraph) {
      if (paragraph.trim() === '') return;
      notes.appendChild(make('p', null, paragraph.trim()));
    });
    if (paragraphs.length === 0) {
      notes.appendChild(make('p', null, 'No notes for this release.'));
    }
    article.appendChild(notes);
    list.appendChild(article);
  });
}

function start() {
  fetch(FEED_URL, { cache: 'no-store' })
    .then(function (response) {
      if (!response.ok) throw new Error('HTTP ' + response.status + ' for ' + FEED_URL);
      return response.json();
    })
    .then(function (feed) {
      if (!feed || feed.schema !== 1 || typeof feed.version !== 'string') {
        throw new Error('the feed does not follow schema 1');
      }
      showVersion(feed);
      renderDownloads(feed);
      renderChangelog(feed);
    })
    .catch(function (error) {
      fail(error.message);
    });
}

if (document.readyState === 'loading') {
  document.addEventListener('DOMContentLoaded', start);
} else {
  start();
}
