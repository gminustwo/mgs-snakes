"""Code trees as MakeTree leaves them, for the test runs: a node has two others below it, or none and a token."""


@shape('Vp3Node')
def node(w, cls, at, depth):
    def make(at, levels):
        below = (0, 0)
        if levels and w.r.random() < 0.6:
            below = w.alloc(w.cxx.size(cls)), w.alloc(w.cxx.size(cls))
            for a in below:
                make(a, levels - 1)
        w.put(at + w.field(cls, 'mZero'), '>II', *below)
        w.put(at + w.field(cls, 'mToken'), '>i', -1 if below[0] else w.r.randrange(32))

    make(at, 3)
