function lightBlackSchedule(categories) {
    const totalFrames = 132;
    const modulus = 2147483647;
    const frameTypes = Array(totalFrames);
    const all = Array.from({length: totalFrames}, (_, i) => i);
    const natural = categories.map(category => category.frames.length);
    for (let i = 0; i < categories.length; i++) {
        for (const frame of categories[i].frames) {
            frameTypes[frame] = i;
        }
    }
    const mod = (a, b) => ((a % b) + b) % b;
    const next = state => (state * 48271 + 37) % modulus;
    const initial = (seed, block, salt) => next(
        1 + (seed * 104729 + mod(block, modulus - 1) * 65521 + salt * 7919) % (modulus - 1)
    );

    function turn(seed, step) {
        let state = initial(seed, step, 47) % 16777213;
        state = (state * state + 1399681) % 16777213;
        state = (state * state + 524287) % 16777213;
        return state % 4;
    }

    function shuffle(items, state) {
        for (let i = items.length - 1; i > 0; i--) {
            state = next(state);
            const j = state % (i + 1);
            [items[i], items[j]] = [items[j], items[i]];
        }
    }

    function sourceFrame(seed, step, eligible) {
        const count = eligible.length;
        if (count === 2) {
            return eligible[(initial(seed, 0, 7) % 2 + mod(step, 2)) % 2];
        }
        const index = mod(step, count);
        const block = (step - index) / count;
        const order = eligible.slice();
        shuffle(order, initial(seed, block, 7));
        if (count > 2 && index < 2 && order[0] === eligible[next(initial(seed, block - 1, 7)) % count]) {
            [order[0], order[1]] = [order[1], order[0]];
        }
        return order[index];
    }

    function pick(seed, step, weights) {
        const total = weights.reduce((a, b) => a + b, 0);
        if (total <= 0) {
            return {frame: -1, rotation: 0};
        }
        const rotation = turn(seed, step);
        if (weights.every((weight, i) => Math.abs(weight * totalFrames / total - natural[i]) < 1e-10)) {
            return {frame: sourceFrame(seed, step, all), rotation};
        }
        const active = weights.map((weight, i) => ({weight, i})).filter(item => item.weight > 0);
        if (active.length === 1) {
            return {frame: sourceFrame(seed, step, categories[active[0].i].frames), rotation};
        }
        const rates = weights.map(value => value * totalFrames / total);
        const offsets = weights.map((_, i) => (initial(seed, i, 113) + 0.5) / modulus);
        const prefix = (block, i) => Math.floor(block * rates[i] + offsets[i]);
        const blockStart = block => rates.reduce((a, _, i) => a + prefix(block, i), 0);
        let block = Math.floor(step / totalFrames);
        while (blockStart(block) > step) {
            block--;
        }
        while (blockStart(block + 1) <= step) {
            block++;
        }
        const schedule = [];
        for (let i = 0; i < categories.length; i++) {
            const count = prefix(block + 1, i) - prefix(block, i);
            for (let j = 0; j < count; j++) {
                schedule.push(i);
            }
        }
        shuffle(schedule, initial(seed, block, 57));
        const index = step - blockStart(block);
        const category = schedule[index];
        let draw = prefix(block, category);
        for (let i = 0; i < index; i++) {
            if (schedule[i] === category) {
                draw++;
            }
        }
        return {frame: sourceFrame(seed + 8191 * (category + 1), draw, categories[category].frames), rotation};
    }

    return {pick, turn, frameTypes, natural};
}

if (typeof module !== "undefined" && module.exports) {
    module.exports = lightBlackSchedule;
}
