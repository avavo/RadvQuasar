# DroidDeck driver pair

The DroidDeck runtime imports Linux glibc ICDs. Its display driver uses an
Android bionic driver. A pair contains both libraries with separate metadata.
The Linux half is named `libvulkan_radeon.so` for DroidDeck's importer.
Its contents remain the Quasar ICD.

Run **Quasar DroidDeck pair** in GitHub Actions and download the
`Quasar-0.5.9-DroidDeck-Pair` artifact. Extract the Actions artifact once and
import the inner `RADV-Xclipse-Quasar-0.5.9-Pair.zip` through DroidDeck's
driver import. Keep the inner ZIP intact. Select the installed display and
runtime pair, then start a new session. The app may need a full restart to
reload its display driver.

The build reuses the combined 540/940 PGO profile and enables ThinLTO. The
profile was trained on an earlier source revision. The package has no hardware
validation in DroidDeck. Check device access and logs if initialization fails.
Do not treat an import or compilation as proof of rendering compatibility.
