"""A reverb in the middle of its work, its settings, and a heap for its delay lines, for the test runs."""

HEAPS, CURRENT_HEAP = 0x8027E040, 0x8027DE00      # Sdk/OSAlloc: sHeaps, gOSCurrentHeap
AUX_A = 0x801EFF20         # Sdk/AXAux: sAuxA, the samples an effect gets: three times three channels


def heap(w):
    """A current heap with one free block, which sometimes is too small for all the lines."""
    r = w.r
    size = r.choice([0x40000, 0x40000, 0x40000, 0x8000, 0x3000])
    memory, heaps = w.alloc(size + 32), w.alloc(12)
    cell = (memory + 31) & ~31
    w.put(cell, '>3I', 0, 0, size)
    w.put(heaps, '>3I', size, cell, 0)
    w.put(HEAPS, '>I', heaps)
    w.put(CURRENT_HEAP, '>i', 0)


def samples(w):
    """The 160 samples of each channel, once for each run."""
    if not hasattr(w, 'reverb_samples'):
        w.reverb_samples = []
        for _ in range(3):
            one = w.alloc(640)
            w.put(one, '>160i', *[w.r.randrange(-60000, 60000) for _ in range(160)])
            w.reverb_samples.append(one)
        w.objects['int'] = w.reverb_samples
    return w.reverb_samples


@shape('AXFXBuffers')
def buffers(w, cls, at, depth):
    w.put(at, '>3I', *samples(w)[:3])


@shape('ReverbHi')
def reverb_hi(w, cls, at, depth):
    """Delay lines longer than their reach, all three buffers of samples, and gains that keep the sound small."""
    r = w.r
    heap(w)
    for name in ('mAllPass', 'mComb'):
        for i in range(9):
            size = 4 * r.randrange(1, 300)
            line = w.alloc(size)
            w.put(line, '>%df' % (size // 4), *[r.uniform(-3000, 3000) for _ in range(size // 4)])
            w.put(at + w.field(cls, name) + 0x14 * i, '>4If', 4 * r.randrange(size // 4), 4 * r.randrange(size // 4), size,
                  line, r.uniform(-3000, 3000))
    w.put(at + w.field(cls, 'mAllPassGain'), '>f', r.uniform(-0.9, 0.9))
    w.put(at + w.field(cls, 'mCombGain'), '>9f', *[r.uniform(-0.9, 0.9) for _ in range(9)])
    w.put(at + w.field(cls, 'mLowPass'), '>5f', *[r.uniform(-3000, 3000) for _ in range(3)], r.random(), r.random())
    delay = r.choice([0, 0, 1, 2, r.randrange(1, 400)])
    w.put(at + w.field(cls, 'mPreDelaySize'), '>If', delay, r.choice([0, 1, r.random()]))
    for i in range(3):
        line = w.alloc(max(4 * delay, 0x1BC))       # the original writes at +0x1B8 of it, however short it is
        w.put(line, '>100f', *[r.uniform(-3000, 3000) for _ in range(100)]) if delay > 110 else None
        w.put(at + w.field(cls, 'mPreDelayLine') + 4 * i, '>I', line)
        w.put(at + w.field(cls, 'mPreDelayAt') + 4 * i, '>I', line + 4 * r.randrange(max(delay, 1)))
    samples(w)
    for i in range(9):
        w.put(AUX_A + 640 * i, '>160i', *[r.randrange(-60000, 60000) for _ in range(160)])


@shape('AXFXReverbHi')
def settings(w, cls, at, depth):
    """Settings in their range, now and then one beyond it."""
    r = w.r
    w.fill('ReverbHi', at, depth + 1)
    top = {'mTime': 10, 'mPreDelay': 0.1}
    for name in ('mColoration', 'mMix', 'mTime', 'mDamping', 'mPreDelay', 'mCrosstalk'):
        most = top.get(name, 1)
        w.put(at + w.field(cls, name), '>f', r.choice([r.uniform(0.02, 1) * most] * 12 + [0, most, -0.01, most * 1.01]))
    w.put(at + w.field(cls, 'mOff'), '>B', r.choice([0, 0, 0, 1]))
