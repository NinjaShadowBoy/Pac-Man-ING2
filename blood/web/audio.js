// Plays what the game's mixer asks for. Effects are short and kept decoded; music is streamed.

const PLAY = 0, FADE_OUT = 1, STOP = 2, LOUDNESS = 3, HOLD = 4

export class Speakers {
    #context = new AudioContext()
    #files
    #effects = new Map()
    #channels = new Map()
    #holds = 0
    #hidden = false

    constructor(files) {
        this.#files = files
    }

    /** Fetches and decodes the effects. One that fails to load is left silent. */
    async load() {
        await Promise.all(this.#files.filter(file => file.startsWith("effects/")).map(async file => {
            try {
                const response = await fetch(`sounds/${file}`)
                if (!response.ok) throw new Error(`HTTP ${response.status}`)
                this.#effects.set(file, await this.#context.decodeAudioData(await response.arrayBuffer()))
            } catch (error) {
                console.warn(`No sound for ${file}:`, error)
            }
        }))
    }

    run(kind, channel, sound, loops, ms, loudness) {
        switch (kind) {
            case PLAY: return this.#play(channel, this.#files[sound], loops, ms, loudness)
            case FADE_OUT: return this.#fadeOut(channel, ms)
            case STOP: return this.#stop(channel)
            case LOUDNESS: return this.#channels.get(channel)?.volume.gain.setTargetAtTime(loudness, this.#context.currentTime, 0.01)
            case HOLD: return this.#hold(ms)
        }
    }

    /** Silences everything while the page is out of sight. */
    set hidden(hidden) {
        this.#hidden = hidden
        this.#update()
    }

    /** Tries again what the browser did not allow before. To be called when the player touches the page. */
    wake() {
        if (this.#isQuiet) return
        if (this.#context.state !== "running") this.#context.resume()
        for (const voice of this.#channels.values()) if (voice.isBlocked?.()) voice.resume()
    }

    stopAll() {
        for (const channel of [...this.#channels.keys()]) this.#stop(channel)
    }

    #play(channel, file, loops, fadeMs, loudness) {
        this.#stop(channel)
        const voice = file.startsWith("music/") ? this.#stream(file, loops) : this.#effect(file, loops)
        if (!voice) return
        const now = this.#context.currentTime
        voice.fade = new GainNode(this.#context)
        voice.volume = new GainNode(this.#context, { gain: loudness })
        voice.source.connect(voice.fade).connect(voice.volume).connect(this.#context.destination)
        if (fadeMs > 0) {
            voice.fade.gain.setValueAtTime(0, now)
            voice.fade.gain.linearRampToValueAtTime(1, now + fadeMs / 1000)
            voice.fadeIn = { from: now, seconds: fadeMs / 1000 }
        }
        this.#channels.set(channel, voice)
        voice.start()
    }

    #effect(file, loops) {
        const buffer = this.#effects.get(file)
        if (!buffer) return null
        const source = new AudioBufferSourceNode(this.#context, { buffer, loop: loops })
        // The context's clock already pauses these.
        return { source, start: () => source.start(), stop: () => source.stop(), pause() {}, resume() {} }
    }

    #stream(file, loops) {
        const element = new Audio(`sounds/${file}`)
        element.loop = loops
        let blocked = false
        const resume = () => {
            blocked = false
            element.play().catch(error => {
                // Being stopped before it started is not a problem.
                if (error.name === "AbortError") return
                blocked = error.name === "NotAllowedError"
                console.warn(`Cannot play ${file}:`, error)
            })
        }
        return {
            source: this.#context.createMediaElementSource(element),
            start: () => { if (!this.#isQuiet) resume() },
            stop() {
                element.pause()
                element.removeAttribute("src")
                element.load()
            },
            pause: () => element.pause(),
            resume,
            isBlocked: () => blocked,
        }
    }

    #fadeOut(channel, ms) {
        const voice = this.#channels.get(channel)
        if (!voice) return
        const now = this.#context.currentTime
        const { from, seconds } = voice.fadeIn ?? { from: now, seconds: 0 }
        const level = seconds > 0 ? Math.min((now - from) / seconds, 1) : 1
        voice.fade.gain.cancelScheduledValues(now)
        voice.fade.gain.setValueAtTime(level, now)
        voice.fade.gain.linearRampToValueAtTime(0, now + ms / 1000)
        voice.timer = setTimeout(() => this.#stop(channel), ms)
    }

    #stop(channel) {
        const voice = this.#channels.get(channel)
        if (!voice) return
        this.#channels.delete(channel)
        clearTimeout(voice.timer)
        voice.stop()
        voice.volume.disconnect()
    }

    #hold(ms) {
        this.#holds++
        this.#update()
        setTimeout(() => {
            this.#holds--
            this.#update()
        }, ms)
    }

    get #isQuiet() {
        return this.#hidden || this.#holds > 0
    }

    #update() {
        if (this.#isQuiet) this.#context.suspend()
        else this.#context.resume()
        for (const voice of this.#channels.values()) this.#isQuiet ? voice.pause() : voice.resume()
    }
}
