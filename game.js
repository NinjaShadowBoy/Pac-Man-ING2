// The WebAssembly module, wrapped so that the rest of the page needs to know nothing about memory.

const WIDTH = 1280, HEIGHT = 720
const COMMAND_NUMBERS = 6, MAX_COMMANDS = 256

/** `show` gets each new picture. It is only good during the call, as it is the game's own memory. */
export async function loadModule(show) {
    const page = {
        pac_show(at, size) {
            const pixels = new Uint8ClampedArray(instance.exports.memory.buffer, at >>> 0, size)
            show(new ImageData(pixels, WIDTH, HEIGHT))
        },
    }
    const [{ instance }, assets] = await Promise.all([
        fetchFile("pacman.wasm").then(response => WebAssembly.instantiateStreaming(response, { env: page })),
        fetchFile("assets.bin").then(response => response.arrayBuffer()),
    ])
    instance.exports.__wasm_call_ctors?.()
    return new Module(instance.exports, new Uint8Array(assets))
}

export async function fetchFile(url) {
    const response = await fetch(url)
    if (!response.ok) throw new Error(`${url}: HTTP ${response.status}`)
    return response
}

class Module {
    #calls
    #assets

    constructor(calls, assets) {
        this.#calls = calls
        this.#assets = assets
    }

    /** The sounds' files, in the order the game numbers them. */
    get sounds() {
        const room = this.#calls.pac_sounds(0, 0)
        const buffer = new Buffer(this.#calls, room)
        this.#calls.pac_sounds(buffer.at, room)
        const files = JSON.parse(new TextDecoder().decode(buffer.bytes))
        buffer.free()
        return files
    }

    /** Goes on from a save. */
    resume(save) {
        return this.#start([new TextEncoder().encode(save)], this.#calls.pac_new)
    }

    /** Starts from the original's two data files. */
    begin(high, records) {
        return this.#start([high, records], this.#calls.pac_new_from_original)
    }

    #start(files, create) {
        const buffers = [this.#assets, ...files].map(bytes => Buffer.of(this.#calls, bytes))
        const seed = crypto.getRandomValues(new BigUint64Array(1))[0]
        const handle = create(...buffers.flatMap(buffer => [buffer.at, buffer.size]), seed)
        for (const buffer of buffers) buffer.free()
        if (!handle) throw new Error("assets.bin is damaged")
        return new Game(this.#calls, handle)
    }
}

class Game {
    #calls
    #handle
    #commands
    #save

    constructor(calls, handle) {
        this.#calls = calls
        this.#handle = handle
        this.#commands = new Buffer(calls, MAX_COMMANDS * COMMAND_NUMBERS * 8)
        this.#save = new Buffer(calls, 16384)
    }

    /** Lets a whole number of ms pass. Returns false once the player has quit. */
    advance(ms) {
        return this.#calls.pac_advance(this.#handle, ms) === 0
    }

    /** Shows the picture, unless it is still the same. */
    draw() {
        this.#calls.pac_draw(this.#handle)
    }

    key(code, down) {
        this.#calls.pac_key(this.#handle, code, down ? 1 : 0)
    }

    text(character) {
        this.#calls.pac_text(this.#handle, character)
    }

    /** `what` is "move" or "press" for the mouse, or "tap" for a finger. */
    pointer(x, y, what) {
        this.#calls.pac_pointer(this.#handle, x, y, ["move", "press", "tap"].indexOf(what))
    }

    /** Where a finger wants Pac-Man to go: 0 up, 1 right, 2 down, 3 left. */
    steer(way) {
        this.#calls.pac_steer(this.#handle, way)
    }

    /** What the game waits for. See `WISH` in touch.js. */
    wish() {
        return this.#calls.pac_wish(this.#handle)
    }

    /** What the speakers have to do since the last call. */
    takeCommands() {
        const count = this.#calls.pac_audio(this.#handle, this.#commands.at, MAX_COMMANDS * COMMAND_NUMBERS)
        const numbers = new Float64Array(this.#calls.memory.buffer, this.#commands.at, count * COMMAND_NUMBERS)
        return Array.from({ length: count }, (_, i) => Array.from(numbers.subarray(i * COMMAND_NUMBERS, (i + 1) * COMMAND_NUMBERS)))
    }

    /** The save as text, or null if it is the same as last time. */
    takeSave() {
        let length = this.#calls.pac_save(this.#handle, this.#save.at, this.#save.size)
        if (length > this.#save.size) {
            this.#save.free()
            this.#save = new Buffer(this.#calls, length)
            length = this.#calls.pac_save(this.#handle, this.#save.at, this.#save.size)
        }
        return length ? new TextDecoder().decode(this.#save.bytes.subarray(0, length)) : null
    }

    end() {
        this.#calls.pac_drop(this.#handle)
        for (const buffer of [this.#commands, this.#save]) buffer.free()
    }
}

/** A piece of the module's memory. */
class Buffer {
    #calls

    constructor(calls, size) {
        this.#calls = calls
        this.size = size
        this.at = size ? calls.blood_alloc(size, 16) >>> 0 : 0
        if (size && !this.at) throw new Error("out of memory")
    }

    static of(calls, bytes) {
        const buffer = new Buffer(calls, bytes.length)
        buffer.bytes.set(bytes)
        return buffer
    }

    /** Fresh on every use, because growing the memory detaches old views. */
    get bytes() {
        return new Uint8Array(this.#calls.memory.buffer, this.at, this.size)
    }

    free() {
        if (this.size) this.#calls.blood_free(this.at, this.size)
    }
}
