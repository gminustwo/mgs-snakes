"""Chains of objects that come to an end, for the test runs: what an object leads to was made before it."""

@shape('Object')
def chain(w, cls, at, depth):
    older = [0, 0] + [a for a in w.objects.get('Object', []) if a < at]
    w.put(at + w.field(cls, 'mNext'), '>I', w.r.choice(older))
