#pragma once

// Reduced motion (Stage F step 5c, D-129): one setting for the person, not the project, kept in
// their own Parallux settings file and starting from Windows' "Animation effects". When it is on,
// nothing moves for show: the world is a still frame of where the Axis is, the drawer's pictures
// stop their decoration, and nothing blinks or breathes. What reads the sound (the meters, the
// six-second strip, the pan dots) keeps reading it.

namespace px::ui {

bool reducedMotion();
// Saved for next time unless told not to (the tests set it without touching the file).
void setReducedMotion (bool on, bool save = true);

} // namespace px::ui
