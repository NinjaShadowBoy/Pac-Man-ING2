// Playing with fingers: swipes, taps, and the few buttons that stand in for keys.

/** The places of `pacman.Wish`'s names in game/input.blood. */
export const WISH = { nothing: 0, anyKey: 1, choice: 2, way: 3, pauseChoice: 4, name: 5 }
const UP = 0, RIGHT = 1, DOWN = 2, LEFT = 3

/** How far a finger goes, in pixels of the page, before it counts as a swipe, and for each entry of a menu. */
const SWIPE = 18, ENTRY = 36
/** A swipe has to be this much longer one way than across, or it waits to become clearer. */
const CLEARER = 1.2
const LONGEST_TAP_MS = 500

const inMenu = wish => wish === WISH.choice || wish === WISH.pauseChoice

/**
 * Follows one finger at a time on `area`. A turn counts as soon as the finger has gone far enough, and it can
 * go on to the next one without being lifted.
 * `player` has `wish()`, `arrow(way)`, `steer(way)` and `tap(x, y)`, with places as in pointer events.
 */
export function followFingers(area, player) {
    let finger = null

    area.addEventListener("pointerdown", event => {
        if (event.pointerType === "mouse" || finger || event.target.closest("button, form")) return
        finger = { id: event.pointerId, x: event.clientX, y: event.clientY, since: event.timeStamp, swiped: false }
    })

    area.addEventListener("pointermove", event => {
        if (event.pointerId !== finger?.id) return
        const x = event.clientX - finger.x, y = event.clientY - finger.y
        const long = Math.max(Math.abs(x), Math.abs(y)), short = Math.min(Math.abs(x), Math.abs(y))
        const wish = player.wish()
        const step = inMenu(wish) ? ENTRY : SWIPE
        if (long >= SWIPE) finger.swiped = true
        if (long < step || long < short * CLEARER) return
        const way = Math.abs(x) > Math.abs(y) ? (x > 0 ? RIGHT : LEFT) : (y > 0 ? DOWN : UP)
        finger.x = event.clientX
        finger.y = event.clientY
        if (inMenu(wish)) player.arrow(way)
        else if (wish === WISH.way) player.steer(way)
    })

    // On the window, as the finger can be lifted anywhere.
    addEventListener("pointerup", event => {
        if (event.pointerId !== finger?.id) return
        const isTap = !finger.swiped && event.timeStamp - finger.since < LONGEST_TAP_MS
        finger = null
        if (isTap) player.tap(event.clientX, event.clientY)
    })
    addEventListener("pointercancel", event => {
        if (event.pointerId === finger?.id) finger = null
    })
}

/**
 * Shows the buttons and the name's box that fit what the game waits for.
 * `player` has `pause()`, `confirm()`, `mute()` and `name(text)`.
 */
export class TouchPanel {
    #pause = document.getElementById("pause")
    #confirm = document.getElementById("confirm")
    #mute = document.getElementById("mute")
    #form = document.getElementById("name")
    #input = this.#form.querySelector("input")
    #wish = null

    constructor(player) {
        const panel = document.getElementById("panel")
        // The keyboard's focus stays where it is.
        panel.addEventListener("pointerdown", event => event.preventDefault())
        this.#pause.addEventListener("click", () => player.pause())
        this.#confirm.addEventListener("click", () => player.confirm())
        this.#mute.addEventListener("click", () => player.mute())

        const full = document.getElementById("full")
        full.hidden = !document.fullscreenEnabled // iPhones have no full screen for pages.
        full.addEventListener("click", toggleFullScreen)

        this.#form.addEventListener("submit", event => {
            event.preventDefault()
            const name = this.#input.value.trim()
            if (name) player.name(name)
        })
    }

    show(wish) {
        if (wish === this.#wish) return
        this.#wish = wish
        this.#pause.hidden = wish !== WISH.way && wish !== WISH.pauseChoice
        this.#pause.classList.toggle("paused", wish === WISH.pauseChoice)
        this.#pause.setAttribute("aria-label", wish === WISH.pauseChoice ? "Continue" : "Pause")
        this.#confirm.hidden = !inMenu(wish)
        this.#mute.hidden = wish === WISH.name
        const asksName = wish === WISH.name && isTouched()
        this.#form.hidden = !asksName
        if (asksName) {
            this.#input.value = ""
            this.#input.focus() // Some phones only open their keyboard once the box is tapped.
        } else {
            this.#input.blur()
        }
    }
}

const isTouched = () => document.body.classList.contains("touch")

/** Makes room for the buttons, at once on phones and tablets and elsewhere at the first touch. */
export function noticeTouch() {
    const notice = () => document.body.classList.add("touch")
    if (matchMedia("(pointer: coarse)").matches) notice()
    addEventListener("pointerdown", event => { if (event.pointerType === "touch") notice() }, { capture: true })
}

/** "Tap" where there are fingers, "Press any key" where there are keys. */
export function invitation(what) {
    if (!isTouched()) return `Press any key to ${what}`
    const turn = matchMedia("(orientation: portrait)").matches ? "\nTurn your phone sideways for a larger picture" : ""
    return `Tap to ${what}\n\nSwipe to move${turn}`
}

async function toggleFullScreen() {
    try {
        if (document.fullscreenElement) return await document.exitFullscreen()
        await document.documentElement.requestFullscreen({ navigationUI: "hide" })
        await screen.orientation?.lock?.("landscape")
    } catch (error) {
        console.warn("No full screen, or it cannot be turned:", error) // Tablets and computers may refuse to turn.
    }
}
