// Keeps the game playable offline. The core and sound effects are saved when installed; music streams online.

const CACHE = "pac-man-blood-v1"
const CORE = [
    "./",
    "./index.html",
    "./style.css",
    "./main.js",
    "./game.js",
    "./audio.js",
    "./touch.js",
    "./manifest.webmanifest",
    "./icon.png",
    "./icon-180.png",
    "./icon-192.png",
    "./icon-512.png",
    "./icon-maskable-512.png",
    "./data/high.dat",
    "./data/records.dat",
    "./pacman.wasm",
    "./assets.bin",
    "./sounds/effects/alarm.mp3",
    "./sounds/effects/chomp.mp3",
    "./sounds/effects/coin.mp3",
    "./sounds/effects/death.mp3",
    "./sounds/effects/game-over.wav",
    "./sounds/effects/ghost-eaten.wav",
    "./sounds/effects/hurt.wav",
    "./sounds/effects/power.mp3",
    "./sounds/effects/siren.mp3",
    "./sounds/effects/stage-clear.mp3",
    "./sounds/effects/start.mp3",
    "./sounds/effects/type.mp3",
]

self.addEventListener("install", event => {
    event.waitUntil(
        caches.open(CACHE)
            .then(cache => cache.addAll(CORE))
            .then(() => self.skipWaiting()),
    )
})

self.addEventListener("activate", event => {
    event.waitUntil(
        caches.keys()
            .then(keys => Promise.all(
                keys.filter(key => key.startsWith("pac-man-blood-") && key !== CACHE)
                    .map(key => caches.delete(key)),
            ))
            .then(() => self.clients.claim()),
    )
})

self.addEventListener("fetch", event => {
    const { request } = event
    if (request.method !== "GET") return
    const url = new URL(request.url)
    if (url.origin !== self.location.origin) return

    if (request.mode === "navigate") {
        event.respondWith(
            caches.match("./index.html").then(cached => cached ?? fetch(request)),
        )
        return
    }

    // Music tracks are large and browsers send Range headers for <audio>, so leave them to the network.
    if (url.pathname.includes("/sounds/music/")) return

    event.respondWith(
        caches.match(request).then(cached => cached ?? fetch(request)),
    )
})
