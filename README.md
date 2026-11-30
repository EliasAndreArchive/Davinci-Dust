# LightBlack Dust Shuffle

A Windows x64 OpenFX effect for DaVinci Resolve. Shuffle 132 film textures with seeded quarter turns, category weights, color or luma, inversion, and gain. Fine Dust Cleanup fades isolated specks while favoring longer scratches and broader marks. The companion HTML preview has an A/B split and diagnostic layers for source texture, raw marks, targeted dust, protected marks, and cleaned marks.

## Example

![Film-textured still of sunlit trees with visible brush streaks](docs/lightblack-dust-shuffle-example.png)

### Animated example

![Looping example of film-textured footage looking up through sunlit trees](docs/lightblack-dust-shuffle-animation.gif)

## Resolve Inspector

Use Category Weights to set how often each texture appears. Fine Dust Cleanup fades small specks, and Gain and Mix control how visible the marks are.

![LightBlack Dust Shuffle controls in the Resolve Inspector, including category weights, Fine Dust Cleanup, texture color, and shuffle settings](docs/lightblack-dust-shuffle-settings.png)

## Install on Windows

1. Download and extract the [offline setup ZIP](https://github.com/EliasAndreArchive/Davinci-Dust/releases/download/v1.2.0/LightBlack-Dust-Shuffle-v1.2.0-Offline-Setup.zip).
2. Get the [free CinePacks Film FX sample](https://cinepacks.store/products/free-film-fx). Find `LightBlack008.mov` in the Dirty Film FX folder.
3. Double-click **Setup-Offline.bat**, choose the original MOV, and wait for Setup to select the finished bundle in File Explorer. Setup uses the decoder already installed with Resolve.
4. Quit Resolve. Copy the whole `LightBlackDustShuffle.ofx.bundle` folder into `C:\Program Files\Common Files\OFX\Plugins`. Restart Resolve and look for **LightBlack Dust Shuffle** under **Effects Library → Open FX**.

Offline setup requires Windows x64 and a Resolve installation with the compatible decoder files. It was tested with Resolve 21. If Setup reports incompatible decoder files, use the [standard setup ZIP](https://github.com/EliasAndreArchive/Davinci-Dust/releases/download/v1.2.0/LightBlack-Dust-Shuffle-v1.2.0-Windows-Setup.zip) with Python 3 and FFmpeg on PATH. The standard ZIP can also generate the optional HTML preview with `-Preview` and NumPy.

## How the textures work

The release contains no CinePacks footage or extracted textures. The plug-in ships with category labels for the 132 original frame numbers. The builder uses your copy of the exact sample MOV to extract the frames in their original order, crop the sprocket holes, and make the cleanup masks locally. Use the original clip as downloaded so the frame labels line up.

## Build from source

Install Visual Studio Build Tools with the C++ desktop workload and Blackmagic’s OpenFX developer SDK. Open the **x64 Native Tools Command Prompt for Visual Studio** in the repository root.

~~~bat
src\dust\ofx\build.cmd
powershell -File Build-Textures.ps1 -Clip "C:\path\to\LightBlack008.mov" -Preview
~~~

The effect is built under src/dust/ofx/build. The texture builder populates the bundle’s Contents/Resources directory. With -Preview, it also writes a standalone HTML file under outputs. The finished bundle takes about 1.1 GB. It supports OpenCL and a multithreaded CPU path.

## Texture credit

The source footage comes from CinePacks. The movie and generated texture assets are built locally from your own copy under [CinePacks’ terms](https://cinepacks.store/pages/faqs). Third-party OpenFX notices are in [THIRD-PARTY.txt](THIRD-PARTY.txt).
