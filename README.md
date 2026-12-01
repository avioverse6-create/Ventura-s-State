# Ventura's State

Android third-person winter exploration prototype built with C++17, Android NativeActivity and OpenGL ES 3.0.

## Build APK
The GitHub Actions workflow builds a debug APK. Open **Actions → Android APK → Run workflow** or push a commit. Download the `Ventura-State-debug` artifact from the completed run.

## Prototype features
- Landscape Android app, OpenGL ES 3.0
- Third-person follow camera and touch joystick
- Compact winter scene: snow field, one house, two towers and trees
- Minimal health/armor HUD and touch controls
- Procedural snow shading, no low-poly asset packs or unlicensed GTA files

## Character asset
The supplied `gta_sa_ceaser.glb` is intended for integration. The current renderer does not yet decode GLB or retarget a skeleton; it currently renders a temporary animated character proxy. Proper integration needs a glTF loader and a rigged model with animation clips.
