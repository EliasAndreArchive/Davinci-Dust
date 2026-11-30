> **PLEASE READ [INSTALL](#install-on-windows) BEFORE DOWNLOADING.** You'll need to download the free CinePacks sample yourself for the plug-in to work.

# LightBlack Dust Shuffle

A small, free OFX plug-in for DaVinci Resolve that adds 8mm-style dust, specks, scratches, and stains to your footage. It shuffles 132 real film frames, grouped by the size and appearance of their marks, so you can choose how often each kind shows up.

The plug-in is completely free. The source video is licensed and comes separately from CinePacks. The download and the steps below show you where to get the clip and how to set it up.

## Install on Windows

1. **Get the plug-in.** Download and extract the [offline setup ZIP](https://github.com/EliasAndreArchive/Davinci-Dust/releases/download/v1.2.0/LightBlack-Dust-Shuffle-v1.2.0-Offline-Setup.zip).
2. **Get the film clip.** Download the [free CinePacks Film FX sample](https://cinepacks.store/products/free-film-fx), unzip it, and look in the **Dirty Film FX** folder for **LightBlack008.mov**. Use that file as downloaded.
3. **Run Setup.** Double-click **Setup-Offline.bat** in the extracted plug-in folder and choose **LightBlack008.mov**. Wait for File Explorer to open with the finished **LightBlackDustShuffle.ofx.bundle** folder selected. The setup runs locally and uses the decoder that comes with Resolve.
4. **Copy the bundle into Resolve's plug-in folder.** Quit Resolve, then copy the entire **LightBlackDustShuffle.ofx.bundle** folder into **C:\Program Files\Common Files\OFX\Plugins**. Create the **Plugins** folder if it’s missing.
5. **Add it to a clip.** Restart Resolve. On the **Edit** page, open **Effects Library → Open FX**, search for **LightBlack Dust Shuffle**, and drag it onto a clip. Open **Inspector → Effects** to adjust it.

The offline setup was tested on Windows x64 with Resolve 21. If Setup says your Resolve decoder is incompatible, use the [standard setup ZIP](https://github.com/EliasAndreArchive/Davinci-Dust/releases/download/v1.2.0/LightBlack-Dust-Shuffle-v1.2.0-Windows-Setup.zip). That version needs Python 3 and FFmpeg on PATH.

## Example

![Film-textured still of sunlit trees with visible brush streaks](docs/lightblack-dust-shuffle-example.png)

### Animated example

<table>
  <tr>
    <td width="59%" align="center" valign="middle"><img src="docs/lightblack-dust-shuffle-animation.gif" width="467" height="350" alt="Looping film-textured footage looking up through sunlit trees"></td>
    <td width="41%" align="center" valign="middle"><img src="docs/lightblack-dust-shuffle-settings.png" width="323" height="350" alt="LightBlack Dust Shuffle controls in the Resolve Inspector"></td>
  </tr>
</table>

## Resolve Inspector

Use **Category Weights** to dial in your mix of marks. Set a category to zero to leave it out. Try **Fine Dust Cleanup** around **0.65** if the fine specks feel too busy. Use **Mix** to blend the whole effect back into the shot.

## Why do I need the original MOV?

The plug-in stores a category label for each of the 132 frame numbers. Setup reads your copy of the clip in its original order, crops out the sprocket holes, and builds the cleanup masks on your computer. An edited or reordered copy can put those labels on the wrong frames. The release includes the plug-in and builder. [CinePacks sample terms](https://cinepacks.store/products/free-film-fx)

## Build from source

Install Visual Studio Build Tools with the C++ desktop workload and Blackmagic’s OpenFX developer SDK. Open the **x64 Native Tools Command Prompt for Visual Studio** in the repository folder and run:

~~~bat
src\dust\ofx\build.cmd
powershell -File Build-Textures.ps1 -Clip "C:\path\to\LightBlack008.mov" -Preview
~~~

The source build uses Python 3 and FFmpeg. The optional **-Preview** flag also requires NumPy and creates a standalone HTML tester in **outputs**. You can compare the effect before and after cleanup and inspect what the mask removes. The built OFX bundle lives under **src/dust/ofx/build** and takes about **1.1 GB** with textures.

[Third-party OpenFX notices](THIRD-PARTY.txt)
