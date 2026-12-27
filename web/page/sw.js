// Retire the former scanner-only worker. The root worker now keeps the scanner too.
self.addEventListener("install", e => e.waitUntil(self.skipWaiting()));
self.addEventListener("activate", e => e.waitUntil(self.registration.unregister()));
