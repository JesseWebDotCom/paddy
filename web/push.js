// Phone alerts through the browser, with no extra app. enablePush asks for
// permission, subscribes this browser to Paddy's alerts and tells the server.
// It resolves to '' when it worked, or to a plain-English sentence saying what
// to do. Needs https (or localhost) and, on an iPhone, Paddy added to the Home
// Screen first.
(function (root) {
  'use strict';

  function keyBytes(b64url) {
    var pad = '='.repeat((4 - (b64url.length % 4)) % 4);
    var raw = atob((b64url + pad).replace(/-/g, '+').replace(/_/g, '/'));
    var out = new Uint8Array(raw.length);
    for (var i = 0; i < raw.length; i++) out[i] = raw.charCodeAt(i);
    return out;
  }

  async function enablePush(personId, pin) {
    var w = root;
    if (!w.isSecureContext) {
      return 'Phone alerts need a secure address. Open Paddy with https:// (or add it to your Home Screen from an https:// address) and try again.';
    }
    if (!('serviceWorker' in w.navigator) || !('PushManager' in w) || !('Notification' in w)) {
      return 'This browser cannot get alerts from a web page. On an iPhone, tap Share, then Add to Home Screen, and open Paddy from there. Otherwise try Chrome, Firefox, Edge or Safari 16.4 or newer.';
    }
    var permission = w.Notification.permission;
    if (permission === 'denied') {
      return 'Alerts are blocked for this site. Allow notifications for Paddy in the browser settings, then try again.';
    }
    if (permission !== 'granted') {
      try { permission = await w.Notification.requestPermission(); } catch (e) { permission = 'denied'; }
      if (permission !== 'granted') {
        return 'You did not allow alerts. Tap Turn on alerts again and choose Allow.';
      }
    }
    var key;
    try {
      var kr = await fetch('/api/push/key', { headers: { 'X-Paddy': '1' } });
      if (kr.status === 404) return 'This Paddy server has not turned on phone alerts.';
      if (!kr.ok) return "Could not get the alert key from Paddy. Sign in again and retry.";
      key = (await kr.text()).trim();
    } catch (e) {
      return "Can't reach Paddy. Check the server is running.";
    }
    var sub;
    try {
      var reg = await w.navigator.serviceWorker.register('/sw.js');
      await w.navigator.serviceWorker.ready;
      var existing = await reg.pushManager.getSubscription();
      if (existing) await existing.unsubscribe(); // a key from an older Paddy install would be refused
      sub = await reg.pushManager.subscribe({ userVisibleOnly: true, applicationServerKey: keyBytes(key) });
    } catch (e) {
      return 'Your browser would not set up alerts (' + (e && e.message ? e.message : 'unknown reason') + '). Check that notifications are allowed for Paddy and try again.';
    }
    try {
      var r = await fetch('/api/people/push', {
        method: 'POST',
        headers: { 'X-Paddy': '1', 'Content-Type': 'application/json' },
        body: JSON.stringify({ id: personId, pin: String(pin), subscription: sub.toJSON() })
      });
      if (!r.ok) {
        var msg = (await r.text()).trim();
        return msg || 'Paddy could not save this phone for alerts. Try again.';
      }
    } catch (e) {
      return "Can't reach Paddy. Check the server is running.";
    }
    return '';
  }

  root.enablePush = enablePush;
  if (typeof module !== 'undefined' && module.exports) module.exports = { enablePush: enablePush, keyBytes: keyBytes };
})(typeof window !== 'undefined' ? window : globalThis);
