"""Decoders whose first field is a message with a way back to a decoder, for the test runs."""

KINDS = [9, 9, 9, 15, 15, 12, 0]        # kHere, kCancelled, kBytesUsed and none (Sound/StreamParts.h)


@shape('OSMessageQueue')
def decoders(w, cls, at, depth):
    """What a void* leads to in this unit is an OggPlay or a StreamMessage, and an OggPlay begins with one."""
    r = w.r
    if hasattr(w, 'decoders'):
        w.objects['void'] = w.decoders
        return
    made = w.objects['void'] = w.decoders = [w.alloc(0x400) for _ in range(4)]
    for one in made:
        stream, play = w.alloc(0x10C), w.alloc(0x1C)
        w.put(play + w.field('StreamPlay', 'mOgg'), '>I', r.choice(made))
        w.put(stream + w.field('SoundStream', 'mPlay'), '>I', play)
        w.fill('OggPlay', one, 3)
        w.put(one, '>IIiB', stream, one, r.choice(KINDS), r.randrange(2))
        w.put(one + w.field('OggPlay', 'mStream'), '>I', stream)
        w.put(one + w.field('OggPlay', 'mBytes'), '>I', w.alloc(256))
        w.put(one + w.field('OggPlay', 'mCount'), '>I', r.choice([0, 1, 7, 32, 200]))
