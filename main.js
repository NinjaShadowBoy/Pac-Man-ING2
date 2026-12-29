import { Speakers } from "./audio.js"
import { fetchFile, loadModule } from "./game.js"
import { WISH, TouchPanel, followFingers, invitation, noticeTouch } from "./touch.js"

const SAVE_KEY = "pac-man-blood"
/** The places of `pacman.Key`'s names in game/input.blood. */
const KEYS = { ArrowUp: 0, ArrowRight: 1, ArrowDown: 2, ArrowLeft: 3, Enter: 4, " ": 5, Backspace: 6, Escape: 7, m: 8, M: 8 }
const ENTER = 4, SPACE = 5, MUTE = 8, OTHER = 9
/** After a longer pause than this, such as in a hidden tab, the game goes on where it was. */
const LONGEST_FRAME_MS = 100
/**
 * Some phones ask for 120 pictures a second. If one takes longer than `QUICK_MS`, every other one is left out:
 * 60 that come evenly look smoother than as many as the phone can manage, and keep it cooler.
 */
const SHORTEST_FRAME_MS = 10, QUICK_MS = 3

const canvas = document.getElementById("screen")
const context = canvas.getContext("2d", { alpha: false })
const gate = document.getElementById("gate")
const install = document.getElementById("install")

let speakers = null
let game = null
/** Brings the game and its sounds up to a moment. Set while a game is being played. */
let catchUp = null
let installPrompt = null

if ("serviceWorker" in navigator) {
    navigator.serviceWorker.register("./sw.js").catch(error => console.warn("Offline mode unavailable:", error))
}

addEventListener("beforeinstallprompt", event => {
    event.preventDefault()
    installPrompt = event
    install.hidden = gate.hidden
})

addEventListener("appinstalled", () => {
    installPrompt = null
    install.hidden = true
})

install.addEventListener("click", async event => {
    event.stopPropagation()
    if (!installPrompt) return
    const prompt = installPrompt
    installPrompt = null
    install.hidden = true
    await prompt.prompt()
    await prompt.userChoice
})

/** Shows a message over the game and waits for a key or a click, which browsers want before any sound. */
function waitAtGate(message) {
    gate.textContent = message
    gate.disabled = false
    gate.hidden = false
    install.hidden = !installPrompt
    gate.focus()
    return new Promise(resolve => {
        const listening = new AbortController()
        const go = event => {
            if (event.type === "keydown" && (isForBrowser(event) || event.target === install)) return
            event.preventDefault()
            listening.abort()
            gate.hidden = true
            install.hidden = true
            canvas.focus()
            resolve()
        }
        gate.addEventListener("click", go, listening)
        addEventListener("keydown", go, listening)
    })
}

function fail(error) {
    console.error(error)
    speakers?.stopAll()
    game = null
    gate.hidden = false
    gate.disabled = true
    install.hidden = true
    gate.textContent = `Something went wrong: ${error.message}\nReload the page to try again.`
}

function readSave() {
    try {
        return localStorage.getItem(SAVE_KEY)
    } catch {
        return null // Storage can be turned off. The game then starts afresh each time.
    }
}

function writeSave(text) {
    try {
        localStorage.setItem(SAVE_KEY, text)
    } catch (error) {
        console.warn("The game cannot be saved:", error)
    }
}

async function startGame(module) {
    const save = readSave()
    if (save) return module.resume(save)
    const files = await Promise.all(["data/high.dat", "data/records.dat"].map(async url =>
        new Uint8Array(await (await fetchFile(url)).arrayBuffer())))
    return module.begin(...files)
}

/** Runs one game until the player quits. */
function play() {
    return new Promise((resolve, reject) => {
        let last = performance.now()
        let owed = 0
        const end = settle => {
            catchUp = null
            settle()
        }
        catchUp = now => {
            try {
                // A frame's time is that of its start, which can be before the last key.
                const passed = Math.max(now - last, 0)
                last += passed
                owed += Math.min(passed, LONGEST_FRAME_MS)
                const ms = Math.floor(owed)
                owed -= ms
                const goesOn = game.advance(ms)
                for (const command of game.takeCommands()) speakers.run(...command)
                const save = game.takeSave()
                if (save) writeSave(save)
                if (!goesOn) end(resolve)
            } catch (error) {
                end(() => reject(error))
            }
        }
        let drawnAt = 0
        let cost = 0
        const draw = now => {
            if (cost > QUICK_MS && now - drawnAt < SHORTEST_FRAME_MS) return
            drawnAt = now
            const start = performance.now()
            game.draw()
            cost += (performance.now() - start - cost) / 30
        }
        const frame = now => {
            catchUp?.(now)
            if (!catchUp) return
            try {
                draw(now)
                panel.show(game.wish())
                requestAnimationFrame(frame)
            } catch (error) {
                end(() => reject(error))
            }
        }
        requestAnimationFrame(frame)
    })
}

/** Passes input on, and answers it at once: sounds do not wait for the next frame. */
function send(input) {
    if (!catchUp) return
    catchUp(performance.now())
    if (!catchUp) return
    input(game)
    catchUp(performance.now())
}

/** Browser shortcuts and function keys are not for the game. */
function isForBrowser(event) {
    return event.ctrlKey || event.metaKey || event.altKey || /^F\d+$/.test(event.key)
}

/** Presses a key and lets it go. */
function press(code) {
    send(game => {
        game.key(code, true)
        game.key(code, false)
    })
}

/** Where on the picture something on the page is. */
function onPicture(clientX, clientY) {
    const box = canvas.getBoundingClientRect()
    return [(clientX - box.left) * canvas.width / box.width, (clientY - box.top) * canvas.height / box.height]
}

/** The phone's keyboard writes in a box of its own. */
const isInBox = event => event.target instanceof HTMLInputElement

addEventListener("keydown", event => {
    if (isInBox(event)) return
    // AltGr counts as Ctrl and Alt on some systems, and is needed to type some letters.
    const typed = [...event.key].length === 1 && (!isForBrowser(event) || event.getModifierState("AltGraph"))
    if (!game || (isForBrowser(event) && !typed)) return
    event.preventDefault()
    const code = KEYS[event.key] ?? OTHER
    send(game => {
        if (code !== MUTE || !event.repeat) game.key(code, true)
        if (typed) game.text(event.key.codePointAt(0))
    })
})

addEventListener("keyup", event => {
    if (!isInBox(event)) send(game => game.key(KEYS[event.key] ?? OTHER, false))
})

for (const type of ["pointermove", "pointerdown"]) {
    canvas.addEventListener(type, event => {
        if (event.pointerType !== "mouse") return
        send(game => game.pointer(...onPicture(event.clientX, event.clientY), type === "pointerdown" ? "press" : "move"))
    })
}

noticeTouch()
followFingers(document.querySelector("main"), {
    wish: () => game?.wish() ?? WISH.nothing,
    arrow: press,
    steer: way => send(game => game.steer(way)),
    tap(x, y) {
        const wish = game?.wish()
        if (wish === WISH.anyKey) press(ENTER)
        else if (wish === WISH.choice || wish === WISH.pauseChoice) send(game => game.pointer(...onPicture(x, y), "tap"))
    },
})
const panel = new TouchPanel({
    pause: () => press(SPACE),
    confirm: () => press(ENTER),
    mute: () => press(MUTE),
    name(text) {
        send(game => {
            for (const character of text) game.text(character.codePointAt(0))
        })
        press(ENTER)
    },
})

// Phones only let music start from a touch, and stop it for calls.
for (const type of ["pointerup", "click"]) addEventListener(type, () => speakers?.wake())

document.addEventListener("visibilitychange", () => {
    // A phone's game waits for the player to pick it up again.
    if (document.hidden && document.body.classList.contains("touch") && game?.wish() === WISH.way) press(SPACE)
    if (speakers) speakers.hidden = document.hidden
})

try {
    const module = await loadModule(picture => context.putImageData(picture, 0, 0))
    let message = invitation("start")
    for (;;) {
        await waitAtGate(message)
        if (!speakers) {
            speakers = new Speakers(module.sounds)
            await speakers.load()
        }
        game = await startGame(module)
        await play()
        const finished = game
        game = null
        finished.end()
        speakers.stopAll()
        message = `Thanks for playing!\n${invitation("play again")}`
    }
} catch (error) {
    fail(error)
}
