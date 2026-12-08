// Keeps the app shell available when the server is briefly unreachable.
// Live data (/api) is never cached.
const V = 'paddy-v42';
const SHELL = ['/', '/app.css', '/app.js', '/gesture.js', '/heat.js', '/qr.js', '/push.js', '/tones.js', '/lessons.js', '/jobnames.js', '/materials.js', '/tips.js', '/help.js', '/guide.js', '/find.js', '/watch.js', '/health.js', '/printstrings.js', '/printscreen.js', '/home.js', '/saver.js', '/manifest.webmanifest', '/icons/icon-192.png', '/icons/mascot.png', '/img/poses/offline.webp', '/img/poses/offline@2x.webp', '/img/poses/connecting.webp', '/img/poses/connecting@2x.webp', '/img/poses/offline.png', '/img/poses/connecting.png'];
// Phone alerts: the server sends {title, body}; the page never has to be open.
self.addEventListener('install', e => { e.waitUntil(caches.open(V).then(c => c.addAll(SHELL)).then(() => self.skipWaiting())); });
self.addEventListener('activate', e => {
  e.waitUntil(caches.keys().then(ks => Promise.all(ks.filter(k => k !== V).map(k => caches.delete(k)))).then(() => self.clients.claim()));
});
self.addEventListener('fetch', e => {
  const u = new URL(e.request.url);
  if (e.request.method !== 'GET' || u.origin !== location.origin || u.pathname.startsWith('/api/')) return;
  // Network first so updates show up; fall back to the cache when offline.
  e.respondWith(fetch(e.request).then(r => {
    if (r.ok) { // only good answers: a 401, 404 or 500 kept here would be shown again when the server is down
      const copy = r.clone();
      caches.open(V).then(c => c.put(e.request, copy));
    }
    return r;
  }).catch(() => caches.match(e.request)));
});

self.addEventListener('push', e => {
  let d = {};
  try { d = e.data ? e.data.json() : {}; } catch (err) { d = { body: e.data ? e.data.text() : '' }; }
  const title = d.title || 'Paddy';
  e.waitUntil(self.registration.showNotification(title, {
    body: d.body || '',
    icon: '/icons/icon-192.png',
    badge: '/icons/icon-192.png',
    tag: 'paddy-alert',
    renotify: true
  }));
});
self.addEventListener('notificationclick', e => {
  e.notification.close();
  e.waitUntil(self.clients.matchAll({ type: 'window', includeUncontrolled: true }).then(list => {
    for (const c of list) {
      if (new URL(c.url).origin === location.origin && 'focus' in c) return c.focus();
    }
    return self.clients.openWindow('/');
  }));
});
