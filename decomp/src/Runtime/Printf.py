"""What ParseConversion read, for the test runs with logged calls."""

STACK = 0x74000000


@shape('Conversion')
def conversion(w, cls, at, depth):
    # Format takes a number's length from the end of its own buffer: a made-up text lies elsewhere, and the difference
    # would be a stack address. Numbers are left to the runs with the real functions.
    if at >= STACK:
        kind = at + w.field(cls, 'mKind')
        if w.b.e.get(kind, 1) in b'diouxXfFeEgGaA':
            w.put(kind, 'B', w.r.choice(b'scn%\xff'))
