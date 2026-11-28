"""Parallux palette. Orange is the house colour: the plugin chrome, the logo
and the UI all come from this one list so nothing drifts."""

# core ember ramp, dark to light
VOID      = (18, 12, 10)      # near-black background, warm
DEEP      = (34, 21, 15)      # panel background
UMBER     = (58, 33, 20)      # raised panel
RUST      = (104, 54, 24)     # borders, inactive
EMBER     = (186, 86, 26)     # primary accent
ORANGE    = (232, 124, 38)    # hover, active fill
AMBER     = (248, 170, 72)    # highlights, knob caps
CREAM     = (252, 226, 186)   # text on dark
WHITE     = (255, 255, 255)

# the two poles of the Axis, kept distinct from the chrome
GOLD      = (252, 214, 128)   # heaven
COOL      = (92, 118, 150)    # the cold end, used sparingly for contrast
ABYSS     = (28, 20, 16)      # below the ground line

UI = dict (bg=VOID, panel=DEEP, raised=UMBER, line=RUST, accent=EMBER,
           hot=ORANGE, cap=AMBER, text=CREAM, bright=WHITE)

def hx (c): return '#%02x%02x%02x' % c
