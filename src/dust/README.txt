LIGHTBLACK DUST SHUFFLE
DaVinci Resolve Fusion effect

INSTALL ON WINDOWS

1. Quit Resolve and extract the ZIP.
2. In File Explorer, open:
   %APPDATA%\Blackmagic Design\DaVinci Resolve\Support\Fusion
3. Copy the extracted Fuses and Templates folders into that Fusion
   folder. Merge the folders when Windows asks. Keep Assets beside
   LightBlack Dust Shuffle.setting inside the effect's folder.
4. Relaunch Resolve. On Edit, search LightBlack Dust Shuffle in
   Effects Library > Toolbox > Effects. Drop it onto a clip and
   select Inspector > Effects. Put it after the light leak if you
   want marks to sit over the flares.

CONTROLS

Texture Color
  Luma Only composites grayscale marks. Color retains the color
  of the source marks after correcting for the film base.
Invert
  Switches between dark marks and bright marks.
Brightness
  Controls how strongly weak marks are brought up. Zero is neutral.
Gain
  Scales the strength before clipping. Try 1.5 for stronger dust.
Mix
  Blends the result with the footage. Lower it to soften even the
  strongest scratches.
Clean Base
  Removes faint residue from the film base. Lower it for more grain
  and raise it for a cleaner background with stronger marks.
Seed / Random Quarter Turns
  Seed changes the source order and rotation. The same seed at
  the same clip-relative frame produces the same texture. The
  four orientations are 0, 90, 180 and 270 degrees.
Hold Frames
  How many timeline frames each texture stays visible. At 1, a
  new source frame is used every timeline frame.
Square Scaling
  Cover Frame fills the image. Fit Entire Square shows the whole
  texture centered in the frame. Both preserve the aspect ratio.

The included 1440 x 1440 color EXR sequence uses a common center
crop across all 132 frames of CinePacks LightBlack008.mov. The
crop removes the sprocket holes. Each pass shuffles the full
set of frames again, with no immediate repeat at a pass boundary.
