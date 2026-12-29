"""A FadingLight whose time is within its frames, for the test runs: the last step sets the frames to 0."""


@shape('FadingLight')
def fading_light(w, cls, at, depth):
    frames = w.r.choice((0, 5, 30, 60, 600))
    w.put(at + w.field(cls, 'mFrames'), '>f', frames)
    w.put(at + w.field(cls, 'mTime'), '>f', frames * w.r.randrange(8) / 8)
