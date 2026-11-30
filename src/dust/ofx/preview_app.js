(() => {
    "use strict";
    const get = id => document.getElementById(id);
    const range = get("time");
    const metadata = get("metadata");
    const status = get("status");
    const canvas = get("surface");
    const gl = canvas.getContext("webgl2", {alpha: false, antialias: false, preserveDrawingBuffer: true});
    if (!gl) {
        status.textContent = "WebGL 2 is required. Try opening this file in Chrome or Edge.";
        return;
    }

    const vertex = `#version 300 es
    void main() {
        vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
        gl_Position = vec4(p, 0.0, 1.0);
    }`;
    const fragment = `#version 300 es
    precision highp float;
    precision highp int;
    uniform sampler2D textureFrame;
    uniform sampler2D plate;
    uniform vec2 viewport, textureFit, plateFit;
    uniform vec3 reference;
    uniform vec4 settings;
    uniform ivec4 info;
    uniform int hasTexture, hasPlate;
    uniform float cleanup, split;
    out vec4 outputColor;

    vec3 testPlate(vec2 uv) {
        float gray = mix(0.25, 0.72, smoothstep(0.32, 0.62, uv.y));
        gray *= 0.84 + 0.16 * smoothstep(0.05, 0.95, uv.x);
        float shadow = smoothstep(0.26, 0.65, uv.x + 0.45 * uv.y);
        gray = mix(gray * 0.62, gray, shadow);
        return vec3(gray * 1.02, gray, gray * 0.96);
    }

    void main() {
        vec2 uv = gl_FragCoord.xy / viewport;
        vec2 plateUv = (uv - 0.5) / plateFit + 0.5;
        vec3 base = hasPlate > 0 ? texture(plate, vec2(plateUv.x, 1.0 - plateUv.y)).rgb : testPlate(uv);
        vec2 at = (uv - 0.5) / textureFit + 0.5;
        bool inside = hasTexture > 0 && all(greaterThanEqual(at, vec2(0.0))) && all(lessThanEqual(at, vec2(1.0)));
        if (!inside) {
            outputColor = vec4(info.w < 2 ? base : vec3(0.024, 0.027, 0.024), 1.0);
            return;
        }
        if (info.x == 1) at = vec2(1.0 - at.y, at.x);
        else if (info.x == 2) at = 1.0 - at;
        else if (info.x == 3) at = vec2(at.y, 1.0 - at.x);
        vec4 sampleValue = texture(textureFrame, vec2(at.x, 1.0 - at.y));
        if (info.w == 2) {
            outputColor = vec4(sampleValue.rgb, 1.0);
            return;
        }

        const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
        vec3 mark = 1.0 - sampleValue.rgb / reference;
        if (info.y == 0) mark = vec3(dot(mark, luma));
        mark = clamp((mark - settings.x) / (1.0 - settings.x), 0.0, 1.0);
        if (settings.y != 1.0) mark = pow(mark, vec3(settings.y));
        vec3 raw = clamp(mark * settings.z, 0.0, 1.0) * settings.w;
        vec3 clean = raw * (1.0 - sampleValue.a * cleanup);
        if (info.w >= 3) {
            vec3 dark = vec3(0.029, 0.034, 0.032);
            if (info.w == 3) dark += raw * 2.7;
            if (info.w == 4) dark += vec3(1.0, 0.45, 0.31) * dot(raw, luma) * sampleValue.a * 3.4;
            if (info.w == 5) dark += vec3(0.45, 0.87, 0.83) * dot(raw, luma) * (1.0 - sampleValue.a) * 3.4;
            if (info.w == 6) dark += clean * 2.7;
            outputColor = vec4(clamp(dark, 0.0, 1.0), 1.0);
            return;
        }
        vec3 strength = info.w == 1 && uv.x < split ? raw : clean;
        vec3 result = info.z > 0 ? base + strength * (1.0 - base) : base * (1.0 - strength);
        if (info.w == 1 && abs(uv.x - split) < 1.0 / viewport.x) result = vec3(0.95, 0.77, 0.49);
        outputColor = vec4(result, 1.0);
    }`;

    function compile(type, source) {
        const shader = gl.createShader(type);
        gl.shaderSource(shader, source);
        gl.compileShader(shader);
        if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) {
            throw new Error(gl.getShaderInfoLog(shader));
        }
        return shader;
    }
    const program = gl.createProgram();
    try {
        gl.attachShader(program, compile(gl.VERTEX_SHADER, vertex));
        gl.attachShader(program, compile(gl.FRAGMENT_SHADER, fragment));
        gl.linkProgram(program);
        if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
            throw new Error(gl.getProgramInfoLog(program));
        }
    } catch (error) {
        status.textContent = "Could not initialize the preview renderer.";
        console.error(error);
        return;
    }
    gl.useProgram(program);
    gl.bindVertexArray(gl.createVertexArray());
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    const uniforms = Object.fromEntries([
        "textureFrame", "plate", "viewport", "textureFit", "plateFit", "reference", "settings",
        "info", "hasTexture", "hasPlate", "cleanup", "split"
    ].map(key => [key, gl.getUniformLocation(program, key)]));
    const frameTex = gl.createTexture();
    const plateTex = gl.createTexture();
    for (const [slot, tex] of [frameTex, plateTex].entries()) {
        gl.activeTexture(gl.TEXTURE0 + slot);
        gl.bindTexture(gl.TEXTURE_2D, tex);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 1, 1, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(4));
    }
    gl.uniform1i(uniforms.textureFrame, 0);
    gl.uniform1i(uniforms.plate, 1);

    const schedule = lightBlackSchedule(DATA.categories);
    const values = {cleanup: 0, brightness: 0, gain: 1, mix: 0.8, cleanBase: 0.012,
        color: 0, invert: 0, seed: 33, rotate: 1, hold: 1, fit: 0};
    DATA.categories.forEach((cat, i) => { values[cat.key] = schedule.natural[i]; });
    const defaults = {...values};
    const widgets = new Map();
    const labels = new Map();
    let view = 1;
    let pack = null;
    let plateAspect = 0;
    let uploaded = "";
    let request = 0;
    let playing = false;
    let previousTick = 0;
    let animationRequest = 0;
    let frameAspect = 16 / 9;
    const cache = new Map();
    const descriptions = [
        "The selected texture composited over your image or the built-in test plate.",
        "Drag Split to compare. The left side shows the original texture at the same settings.",
        "The cropped LightBlack source at the current rotation and fit.",
        "The texture marks at the current tone settings, before Fine Dust Cleanup.",
        "Warm highlights show fine details eligible for cleanup. The display is boosted for inspection.",
        "Teal highlights show the marks the cleanup mask favors keeping.",
        "The remaining marks after the current Fine Dust Cleanup value."
    ];

    function showWeights() {
        const total = DATA.categories.reduce((sum, item) => sum + values[item.key], 0);
        DATA.categories.forEach(({key}) => {
            const weight = values[key];
            labels.get(key).textContent = total ? `${weight} · ${(weight * 100 / total).toFixed(1)}%` : "0 · 0%";
        });
    }

    function slider(host, key, label, min, max, step, digits) {
        const row = document.createElement("div");
        row.className = "control";
        const caption = document.createElement("label");
        caption.htmlFor = key;
        caption.textContent = label;
        const value = document.createElement("output");
        value.className = "readout";
        value.setAttribute("for", key);
        const input = Object.assign(document.createElement("input"), {
            type: "range", id: key, min, max, step, value: values[key]
        });
        widgets.set(key, input);
        labels.set(key, value);
        input.addEventListener("input", () => {
            values[key] = Number(input.value);
            value.textContent = values[key].toFixed(digits);
            showWeights();
            render();
        });
        value.textContent = values[key].toFixed(digits);
        row.append(caption, value, input);
        get(host).append(row);
    }

    function choice(host, key, label, options) {
        const row = document.createElement("label");
        row.className = "choice";
        row.textContent = label;
        const input = document.createElement("select");
        input.id = key;
        for (let i = 0; i < options.length; i++) {
            input.add(new Option(options[i], i, false, i === values[key]));
        }
        widgets.set(key, input);
        input.addEventListener("change", () => {
            values[key] = Number(input.value);
            render();
        });
        row.append(input);
        get(host).append(row);
    }

    function toggle(host, key, label) {
        const row = document.createElement("label");
        row.className = "toggle";
        const input = Object.assign(document.createElement("input"), {type: "checkbox", id: key, checked: !!values[key]});
        widgets.set(key, input);
        input.addEventListener("change", () => {
            values[key] = Number(input.checked);
            render();
        });
        row.append(input, label);
        get(host).append(row);
    }

    slider("cleanupControl", "cleanup", "Fine Dust Cleanup", 0, 1, 0.01, 2);
    DATA.categories.forEach(({key, label}) => slider("weights", key, label, 0, 100, 1, 0));
    choice("textureControls", "color", "Texture Color", ["Luma Only", "Color"]);
    toggle("textureControls", "invert", "Invert marks");
    slider("textureControls", "brightness", "Brightness", -2, 2, 0.01, 2);
    slider("textureControls", "gain", "Gain", 0, 4, 0.01, 2);
    slider("textureControls", "mix", "Mix", 0, 1, 0.01, 2);
    slider("textureControls", "cleanBase", "Clean Base", 0, 0.18, 0.001, 3);
    slider("shuffleControls", "seed", "Seed", 1, 9999, 1, 0);
    slider("shuffleControls", "hold", "Hold Frames", 1, 16, 1, 0);
    toggle("shuffleControls", "rotate", "Random quarter turns");
    choice("shuffleControls", "fit", "Square scaling", ["Cover Frame", "Fit Entire Square"]);
    showWeights();
    for (let i = 0; i < DATA.refs.length; i++) {
        get("source").add(new Option(`${String(i).padStart(3, "0")} · ${DATA.categories[schedule.frameTypes[i]].label}`, i));
    }

    function setView(next) {
        view = next;
        for (const button of get("views").querySelectorAll("button")) {
            button.setAttribute("aria-pressed", Number(button.dataset.view) === view);
        }
        get("compareLabels").hidden = view !== 1;
        get("split").hidden = view !== 1;
        get("splitLabel").hidden = view !== 1;
        get("description").textContent = descriptions[view];
        render();
    }

    function draw(frame, rotation) {
        const f = 1 / frameAspect;
        const fit = values.fit ? Math.min : Math.max;
        const p = plateAspect ? plateAspect / frameAspect : 1;
        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, frameTex);
        gl.activeTexture(gl.TEXTURE1);
        gl.bindTexture(gl.TEXTURE_2D, plateTex);
        gl.viewport(0, 0, canvas.width, canvas.height);
        gl.uniform2f(uniforms.viewport, canvas.width, canvas.height);
        gl.uniform2f(uniforms.textureFit, fit(1, f), fit(1, 1 / f));
        gl.uniform2f(uniforms.plateFit, Math.max(1, p), Math.max(1, 1 / p));
        gl.uniform3fv(uniforms.reference, frame >= 0 ? DATA.refs[frame] : [1, 1, 1]);
        gl.uniform4f(uniforms.settings, values.cleanBase, 2 ** -values.brightness, values.gain, values.mix);
        gl.uniform4i(uniforms.info, rotation, values.color, values.invert, view);
        gl.uniform1i(uniforms.hasTexture, frame >= 0 ? 1 : 0);
        gl.uniform1i(uniforms.hasPlate, plateAspect ? 1 : 0);
        gl.uniform1f(uniforms.cleanup, values.cleanup);
        gl.uniform1f(uniforms.split, Number(get("split").value));
        gl.drawArrays(gl.TRIANGLES, 0, 3);
    }

    async function getFrame(frame) {
        const existing = cache.get(frame);
        if (existing) {
            cache.delete(frame);
            cache.set(frame, existing);
            return existing;
        }
        const file = pack;
        const pending = (async () => {
            if (file) {
                const bytes = 1440 * 1440 * 4;
                return {size: 1440, data: new Uint8Array(await file.slice(24 + frame * bytes, 24 + (frame + 1) * bytes).arrayBuffer())};
            }
            if (!globalThis.DecompressionStream) {
                throw new Error("Open in a recent Chrome or Edge, or choose the full-res texture pack.");
            }
            const compressed = Uint8Array.from(atob(DATA.textures[frame]), c => c.charCodeAt(0));
            const stream = new Blob([compressed]).stream().pipeThrough(new DecompressionStream("deflate"));
            return {size: DATA.size, data: new Uint8Array(await new Response(stream).arrayBuffer())};
        })();
        cache.set(frame, pending);
        if (cache.size > (file ? 5 : 12)) {
            cache.delete(cache.keys().next().value);
        }
        return pending;
    }

    async function render() {
        const serial = ++request;
        const t = Number(range.value);
        const step = Math.floor(t / values.hold);
        const manual = Number(get("source").value);
        const selection = manual >= 0
            ? {frame: manual, rotation: schedule.turn(values.seed, step)}
            : schedule.pick(values.seed, step, DATA.categories.map(item => values[item.key]));
        const frame = selection.frame;
        const rotation = values.rotate ? selection.rotation : 0;
        if (frame < 0) {
            metadata.textContent = `Frame ${t} · All weights zero`;
            draw(-1, 0);
            return;
        }
        const id = `${pack ? "full" : "preview"}:${frame}`;
        try {
            if (uploaded !== id) {
                const texture = await getFrame(frame);
                if (serial !== request) return;
                if (texture.data.length !== texture.size * texture.size * 4) throw new Error("Incomplete texture frame.");
                gl.activeTexture(gl.TEXTURE0);
                gl.bindTexture(gl.TEXTURE_2D, frameTex);
                gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, texture.size, texture.size, 0, gl.RGBA, gl.UNSIGNED_BYTE, texture.data);
                uploaded = id;
            }
            const type = DATA.categories[schedule.frameTypes[frame]].label;
            metadata.textContent = `Frame ${t} · Source ${String(frame).padStart(3, "0")} · ${type} · ${rotation * 90}°`;
            status.textContent = pack ? "1440 × 1440 · Native texture pack" : "360 × 360 · Embedded preview";
            draw(frame, rotation);
        } catch (error) {
            if (serial === request) status.textContent = error.message;
        }
    }

    function setPlaying(value) {
        playing = value;
        get("playButton").textContent = value ? "Pause" : "Play";
        if (playing) {
            get("source").value = -1;
            previousTick = 0;
            animationRequest = requestAnimationFrame(playback);
        } else {
            cancelAnimationFrame(animationRequest);
        }
    }

    function playback(now) {
        if (!playing) return;
        if (!previousTick || now - previousTick >= 1000 / 24) {
            if (previousTick) {
                const advance = Math.max(1, Math.floor((now - previousTick) * 24 / 1000));
                range.value = (Number(range.value) + advance) % (Number(range.max) + 1);
                previousTick += advance * 1000 / 24;
            } else {
                previousTick = now;
            }
            render();
        }
        animationRequest = requestAnimationFrame(playback);
    }

    get("views").addEventListener("click", event => {
        const button = event.target.closest("button[data-view]");
        if (button) setView(Number(button.dataset.view));
    });
    get("tryButton").addEventListener("click", () => {
        values.cleanup = 0.65;
        widgets.get("cleanup").value = 0.65;
        labels.get("cleanup").textContent = "0.65";
        setView(1);
    });
    get("resetButton").addEventListener("click", () => {
        Object.assign(values, defaults);
        for (const [key, widget] of widgets) {
            if (widget.type === "checkbox") {
                widget.checked = !!values[key];
            } else {
                widget.value = values[key];
                if (labels.has(key)) {
                    const digits = widget.step === "1" ? 0 : widget.step === "0.001" ? 3 : 2;
                    labels.get(key).textContent = values[key].toFixed(digits);
                }
            }
        }
        showWeights();
        setView(1);
    });
    get("playButton").addEventListener("click", () => setPlaying(!playing));
    range.addEventListener("input", render);
    get("source").addEventListener("change", () => { setPlaying(false); render(); });
    get("split").addEventListener("input", render);
    get("aspect").addEventListener("change", () => {
        const [w, h] = get("aspect").value.split(":").map(Number);
        frameAspect = w / h;
        canvas.width = Math.round(960 * Math.min(1, frameAspect));
        canvas.height = Math.round(canvas.width / frameAspect);
        render();
    });
    get("plateButton").addEventListener("click", () => get("plateFile").click());
    get("plateFile").addEventListener("change", async event => {
        const file = event.target.files[0];
        if (!file) return;
        try {
            const image = await createImageBitmap(file);
            plateAspect = image.width / image.height;
            gl.activeTexture(gl.TEXTURE1);
            gl.bindTexture(gl.TEXTURE_2D, plateTex);
            gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, image);
            image.close();
            render();
        } catch {
            status.textContent = "Could not open that background image.";
        }
    });
    get("packButton").addEventListener("click", () => get("packFile").click());
    get("packFile").addEventListener("change", async event => {
        const file = event.target.files[0];
        if (!file) return;
        try {
            const header = await file.slice(0, 24).arrayBuffer();
            const bytes = new DataView(header);
            const magic = new TextDecoder().decode(new Uint8Array(header, 0, 7));
            if (magic !== "LBDUST2" || bytes.getUint32(8, true) !== 1440 || bytes.getUint32(12, true) !== 1440 ||
                bytes.getUint32(16, true) !== 132 || bytes.getUint32(20, true) !== 4 ||
                file.size !== 24 + 1440 * 1440 * 4 * 132) {
                throw new Error("Choose LightBlackClean.rgbpack from the v1.2 OFX bundle.");
            }
            pack = file;
            uploaded = "";
            cache.clear();
            render();
        } catch (error) {
            status.textContent = error.message;
        }
    });

    setView(1);
})();
