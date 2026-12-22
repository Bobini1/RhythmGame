# 1. Make a main menu {#theme_tutorial_first_screen}

[Tutorial](https://bobini1.github.io/RhythmGame/theme_tutorial.html) | [Next: QML basics](https://bobini1.github.io/RhythmGame/theme_tutorial_qml.html)

**Goal:** Install a main menu with an image and four working navigation buttons,
then edit its title or color.

[Download 01-main](https://bobini1.github.io/RhythmGame/examples/theme-tutorial/01-main.zip) or
[open the source folder](https://github.com/Bobini1/RhythmGame/tree/master/docs/examples/theme-tutorial/01-main).

## Install the folder

Keep the game open while you work. Extract the download or copy
`docs/examples/theme-tutorial/01-main/` into your user theme directory.
The game creates this directory on first launch and detects new themes
as you add them.

| Platform | User theme directory                               |
|----------|----------------------------------------------------|
| Windows  | `%APPDATA%/RhythmGame/themes/`                     |
| Linux    | `~/.local/share/RhythmGame/themes/`                |
| macOS    | `~/Library/Application Support/RhythmGame/themes/` |

On Linux, use `$XDG_DATA_HOME` instead of `~/.local/share` if it is set.
The game also reads themes from its installation's data directory, where
the Default theme is stored. If both directories contain a theme with the
same folder name, the copy in your user directory takes precedence.

Portable mode is enabled by `portable.ini` in the installation prefix, one
directory above `bin`. In portable mode the game uses the installation's data
directory and doesn't scan a separate user theme directory.

Keep the folder structure intact after extracting the download.

```text
themes/
    01-main/
        theme.json
        main.qml
        images/
            notes.svg
```

## Register the screen

The game reads `theme.json` to find the screens a theme provides. The `scripts`
object maps each screen to a QML file, using paths relative to the theme's
folder. The first example provides only `main`.

\include 01-main/theme.json

The `$schema` URL helps a text editor check the file. It's not required.
The theme's name comes from its folder name, so the example will
appear as `01-main` in the game.

The [default theme config](https://bobini1.github.io/RhythmGame/theme_tutorial.html#theme_tutorial_stuck) lists all screen names.

## Draw the menu

Open `01-main/main.qml`. `QtQuick` supplies the basic visual objects,
`QtQuick.Controls.FluentWinUI3` supplies the buttons and label, and
`QtQuick.Layouts` arranges them. `RhythmGameQml` supplies the game's types.

The examples import the
[FluentWinUI3 style](https://doc.qt.io/qt-6/qtquickcontrols-fluentwinui3.html)
explicitly to give the controls a consistent style. You can use another
Qt Quick Controls style or draw your own controls.

[StandardMainController](https://bobini1.github.io/RhythmGame/qml/qml-rhythmgameqml-standardmaincontroller.html)
handles menu actions, the bound START button and background music. It draws
nothing, so the theme creates buttons whose `onClicked` handlers call
`openSelect()`, `openArena()`, `openSettings()` and `quit()` for the four menu actions.
The component is optional. You can call `globalRoot.openSelect()`,
`globalRoot.openArenaBrowser()`, `globalRoot.openSettings()` and
`globalRoot.quitApplication()` directly.
If you replace it, keep a way for controller users to open song select.
The standard component binds START to `openSelect()`.

\snippet 01-main/main.qml main-actions

\snippet 01-main/main.qml buttons

The image is a file in the theme's `images` folder, and its path is relative to
`main.qml`. Qt's [Image documentation](https://doc.qt.io/qt-6/qml-qtquick-image.html)
explains image sizing, fitting and cropping.

\snippet 01-main/main.qml image

## Keep theme assets in the theme

Keep the images, fonts and sounds used by your interface in the theme folder,
then copy them with the QML files when you install or publish the theme.
`images`, `fonts` and `sounds` are useful folder names, but the game does not
require a particular layout.

Use a relative URL from the QML file that uses the asset, such as
`images/notes.svg`. To use a custom font, load its file with
[FontLoader](https://doc.qt.io/qt-6/qml-qtquick-fontloader.html).

Here is the complete screen:

\include{lineno} 01-main/main.qml

\image html theme-tutorial-main.png "The example menu with FluentWinUI3 controls in dark mode" width=640px

## Choose the theme

Open Settings > Themes > Main Menu and choose `01-main`. Keep your existing
choices for the other screens, then go back to see the new main menu.

Click Song select or press your bound START button. The chosen selection
screen should open. Return to the main menu for the next step. The other
buttons open the Multiplayer screen where you can join an Arena room,
open Settings or quit the game.

## Try edits while the menu is open {#theme_tutorial_try_edits}

Edit the files in the installed `01-main` folder. In `images/notes.svg`,
change the note color from `#a8dcc9` to `#ffcc66` and save. The notes should
turn yellow on the open menu.

Next, change the title `My first theme` in `main.qml` and save. RhythmGame
automatically reloads the QML, so the new title appears on the open menu.

If you make a syntax error, the menu keeps its last working version.
Press F10 to see the error or read `log.txt` next to the `themes` directory.
Fix the error and save again.

Resize the window to a square, a 4:3 rectangle and a wide rectangle. The menu
should stay centered with all four buttons visible. The next lesson explains the
sizing and adds controls you can reuse.
