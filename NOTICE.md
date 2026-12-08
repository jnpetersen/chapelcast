# Third-party notices

## NDI®

NDI® is a registered trademark of Vizrt NDI AB. https://ndi.video/

ChapelCast uses the NDI SDK. The header files in `third_party/ndi/include` are provided by Vizrt NDI AB
under the MIT license printed at the top of each file. Use of NDI is subject to the NDI SDK License Agreement
(http://ndi.link/ndisdk_license). ChapelCast does not redistribute the NDI runtime. Users install it
from https://ndi.video/tools/.

## softcam

`vcam/` is based on softcam (https://github.com/tshino/softcam, commit fa38d89).
Copyright (c) 2020 tshino. MIT License: see `vcam/softcam/LICENSE`.
It has been modified for ChapelCast: the filter name, CLSID and shared-memory names were changed, and the build uses CMake.

## DirectShow base classes

`vcam/softcam/baseclasses` contains the Microsoft DirectShow base classes, as included with softcam.
They come from the Windows SDK samples (https://github.com/microsoft/Windows-classic-samples) and are published by Microsoft under the MIT license.

## Qt

The app uses Qt 6 (https://www.qt.io/) under the GNU LGPL v3. It is linked dynamically,
and the Qt libraries ship as separate DLLs that can be replaced.

## VB-CABLE

ChapelCast sends audio to VB-CABLE, a virtual audio device by VB-Audio Software (https://vb-audio.com/Cable/).
VB-CABLE is donationware. ChapelCast neither bundles nor installs it.
