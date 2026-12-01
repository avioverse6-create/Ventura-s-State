# Ventura's State — winter map prototype

Android NativeActivity + C++17 + OpenGL ES 3.0.

## Added in the winter-map pass
- Five repeating game-art textures: snow ground, compacted snow path, plaster wall, slate roof, tree bark.
- A compact winter scene: one house, two towers, rows of snow-covered conifers and a central snowy track.
- Third-person follow camera, landscape layout and a multi-touch virtual joystick.
- Walking cycle on the temporary character proxy and generated snow-crunch footstep sound.
- Minimal health and armor bars.

The textures in this commit are original game-style patterns generated for this project. They are not photographs and are not ripped from Rockstar archives. Existing GTA/SA-MP assets can only be redistributed when the relevant rights permit it.

## Character asset
The uploaded `gta_sa_ceaser.glb` was inspected: it contains one static mesh and an embedded texture, but no skin/skeleton and no animation clips. It is not yet integrated in this renderer. The current player is a temporary animated proxy; proper skeletal animation requires a rigged character or creating a skeleton and skin weights.

## Build
GitHub Actions builds a debug APK on pushes to `main`. An APK is not considered tested until the workflow succeeds and it has been run on a physical Android 16 device.
