import { Speakers } from "./audio.js"
import { fetchFile, loadModule } from "./game.js"

const SAVE_KEY = "pac-man-blood"
/** The places of `pacman.Key`'s names in game/input.blood. */
const KEYS = { ArrowUp: 0, ArrowRight: 1, ArrowDown: 2, ArrowLeft: 3, Enter: 4, " ": 5, Backspace: 6, Escape: 7, m: 8, M: 8 }
const MUTE = 8, OTHER = 9
/** After a longer pause than this, such as in a hidden tab, the game goes on where it was. */
const LONGEST_FRAME_MS = 100

const canvas = document.getElementById("screen")
const context = canvas.getContext("2d", { alpha: false })
const gate = document.getElementById("gate")

let speakers = null
let game = null
/** Brings the game and its sounds up to a moment. Set while a game is being played. */
let catchUp = null

/** Shows a message over the game and waits for a key or a click, which browsers want before any sound. */
function waitAtGate(message) {
    gate.textContent = message
    gate.disabled = false
    gate.hidden = false
    gate.focus()
    return new Promise(resolve => {
        const listening = new AbortController()
        const go = event => {
            if (event.type === "keydown" && isForBrowser(event)) return
            event.preventDefault()
            listening.abort()
            gate.hidden = true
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
        const frame = now => {
            catchUp?.(now)
            if (!catchUp) return
            try {
                game.draw(context)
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

addEventListener("keydown", event => {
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

addEventListener("keyup", event => send(game => game.key(KEYS[event.key] ?? OTHER, false)))

for (const type of ["mousemove", "mousedown"]) {
    canvas.addEventListener(type, event => {
        const box = canvas.getBoundingClientRect()
        const x = (event.clientX - box.left) * canvas.width / box.width
        const y = (event.clientY - box.top) * canvas.height / box.height
        send(game => game.pointer(x, y, type === "mousedown"))
    })
}

document.addEventListener("visibilitychange", () => {
    if (speakers) speakers.hidden = document.hidden
})

try {
    const module = await loadModule()
    let message = "Press any key to start"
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
        message = "Thanks for playing!\nPress any key to play again"
    }
} catch (error) {
    fail(error)
}
