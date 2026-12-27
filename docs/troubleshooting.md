# Troubleshooting

## Installing

| Problem | What to do |
|---|---|
| macOS says the installer cannot be opened | Allow it once: see [macOS blocks the installer](#macos-blocks-the-installer) |
| macOS says the file is damaged | Delete it and download it again from [Releases](https://github.com/sanyokkua/hp4-gof-xbox-port/releases/latest) |
| Command Line Tools are missing | Open Terminal, type `xcode-select --install`, wait until it finishes, press **Try again** in the installer |
| The installer refuses your disc image | It says why. It must be a supported version, as `.iso`, `.xiso`, `.bin`, `.cue`, or a folder with the unpacked files: see "Supported discs" in the [game notes](games/hpgof.md#supported-discs) |
| The installer accepts your disc image, but the installation stops while the game is translated | The program on the image differs from the one on the USA disc. Make a new image of your own disc; the right checksum is in the [game notes](games/hpgof.md#supported-discs) |
| Not enough disk space | You need about 1.6 GB. Free some space, then try again |
| The installer says the game is running | Quit **Harry Potter Goblet of Fire** first, then try again |
| The installation stops with an error | Try once more. If it stops again, click **Show log** there and report it (below) |

### macOS blocks the installer

The installer is not checked by Apple, so macOS blocks it the first time. Do this only with a file from this project's
[Releases](https://github.com/sanyokkua/hp4-gof-xbox-port/releases/latest) page. The picture is an example: your installer has another name.

1. Open the installer once and close the message with **Done**.
2. Open **System Settings > Privacy & Security** and scroll down to **Security**. Click **Open Anyway** next to the installer's name.

   <img src="screenshots/macos/1-privacy-and-security.webp" width="480" alt="The Security section of Privacy & Security, with Open Anyway next to the blocked installer">

3. macOS asks once more. Click **Open Anyway**.

   <img src="screenshots/macos/2-open-anyway.webp" width="260" alt="macOS asks whether to open the installer, with the buttons Open Anyway and Done">

4. Confirm with Touch ID or your Mac password. The installer opens, and macOS does not ask for this copy again.

   <img src="screenshots/macos/3-touch-id-or-password.webp" width="260" alt="macOS asks for Touch ID or an administrator's password">

You do not need to change **Allow applications from**.

## Playing

| Problem | What to do |
|---|---|
| The game runs slowly | Lower **Resolution Scale** in the settings menu |
| The controller does nothing | Check it in the settings menu: **Controls > Test controller and keys** |
| The settings menu does not open with F1 | On a MacBook press **fn+F1**, or use **Cmd+,** |
| A setting made things worse | **Other > All settings > Reset to default** |

## Known issues

| What you see | When | What to do |
|---|---|---|
| The game gets slow | High Resolution Scale, most in smoke and fire | Choose 4x or lower |
| The ground or a light ends inside the picture | A place built for a 4:3 picture, with **Aspect Ratio** 16:9 or Screen | Choose 4:3 |
| Black bars at the title, the autosave question and in movies | These pictures exist only in 4:3 | Nothing to do |
| Movies move unevenly | They have 25 pictures a second, as on the disc | Nothing to do |
| Start does not end a movie | **Skip Cutscenes** is off, as in the original game | Turn it on in Tweaks. Then press the button when the movie has begun |
| The button pictures show Xbox buttons | With any controller | Use the table in the [Player guide](player-guide.md#controls) |

**Not tested:** The Triwizard tasks, the broom, the maze, the graveyard and the end of the game; two players with two real controllers; 6x and more;
other Macs than an M1 Pro.

## Logs and reports

1. Write down what you did, what you expected and what happened.
2. Open the logs: settings menu, **Other > Logs**. If the game does not start, open the `logs` folder in Finder
   ([where it is](player-guide.md#files-and-folders)). The game's last log is `hpgof.log`; the names with `.1` to `.5` at the end are the ones before it. The installer's logs are
   files named `install-` with the date and time; its error screen opens them with **Show log**.
3. Open an [issue](https://github.com/sanyokkua/hp4-gof-xbox-port/issues) with the game, the port's version, your Mac, the macOS version, a
   screenshot and the log.

Read the log before you attach it: it can contain folder names of your Mac. Never attach game files.
