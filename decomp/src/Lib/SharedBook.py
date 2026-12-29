@shape('static_codebook')
def static_codebook(w, cls, at, depth):
    """A book as a stream holds it: the lengths of a prefix code (with unused entries, now and then too many words for a tree) and the
    values that belong to it."""
    r = w.r
    leaves = [0]
    for _ in range(r.randrange(1, 40)):
        n = leaves.pop(r.randrange(len(leaves)))
        leaves += [n + 1, n + 1] if n < 20 else [n]
    r.shuffle(leaves)
    lengths = [0 if i and r.random() < 0.1 * (w.turn % 3) else max(n, 1) for i, n in enumerate(leaves)]
    if r.random() < 0.1:
        lengths += [1, 1, 1]
    first = next(i for i, n in enumerate(lengths) if n)
    lengths[0], lengths[first] = lengths[first], lengths[0]
    dim, kind = r.randrange(1, 5), r.randrange(3)
    list_at, quant_at = w.alloc(4 * len(lengths)), w.alloc(4 * len(lengths) * dim)
    w.put(list_at, f'>{len(lengths)}i', *lengths)
    values = [r.choice((0, r.randrange(256))) for _ in range(len(lengths) * dim)]
    values[0] = values[0] or 1      # with q_min 0 a book that begins with 0 takes its first exponent from what the stack held
    w.put(quant_at, f'>{len(values)}i', *values)
    w.put(at + w.field(cls, 'dim'), '>ii', dim, len(lengths))
    w.put(at + w.field(cls, 'lengthlist'), '>I', list_at)
    w.put(at + w.field(cls, 'maptype'), '>i', kind)
    for name, least in ('q_min', 0), ('q_delta', 1):     # sign, exponent, 21 bits of mantissa
        w.put(at + w.field(cls, name), '>I', r.randrange(2) << 31 | r.randrange(770, 800) << 21 | r.choice((least, 1, r.randrange(1, 1 << 21))))
    w.put(at + w.field(cls, 'q_quant'), '>ii', 8, r.randrange(2))
    w.put(at + w.field(cls, 'quantlist'), '>I', quant_at)
