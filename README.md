# Subgroup

An Adobe Illustrator plugin for two things Illustrator refuses to do:

- **nest a group inside itself** — *Ctrl+G* does nothing when the selection is already a whole group, which is why subgrouping "needs a third object";
- **align a group's contents to one object inside it** — selecting all of them *is* selecting the group, so *Align* has nothing to align to.

Windows x64, for Illustrator 2026 and Illustrator 2027. Each has an edition of its own: the same program, with the same version number, built against that year's SDK. What was tested for a version is on its [release page](../../releases).

## Install

Take the archive for your Illustrator from the [latest release](../../releases/latest). Its name ends in the year:

| Illustrator | Archive | Folder |
| --- | --- | --- |
| 2026 | *Subgroup-&lt;version&gt;-Illustrator-2026.zip* | *%LOCALAPPDATA%\Adobe Illustrator Plug-ins\30* |
| 2027 | *Subgroup-&lt;version&gt;-Illustrator-2027.zip* | *%LOCALAPPDATA%\Adobe Illustrator Plug-ins\31* |

Put *Subgroup.aip* in the folder for your Illustrator, creating it if it is not there. Point *Edit > Preferences > Plug-ins & Scratch Disks > Additional Plug-ins Folder* at that folder, and restart Illustrator. No admin rights; deleting the *.aip* uninstalls it.

The folder's number is Illustrator's version number. With both installed, each gets the plugin from its own archive, in its own folder, and the preference is set once in each. The plugin file has the same name in both archives, so keep them apart. The 2026 edition does not load in Illustrator 2025.

**Share that folder with your other Illustrator plugins.** Illustrator has only one Additional Plug-ins Folder, so giving each plugin a folder of its own means that pointing the preference at the newest one silently stops the rest from loading. Everything in the one folder loads. Install only one copy: with the same file in both Illustrator's own *Plug-ins* folder and this one, Illustrator ignores this whole folder.

The prebuilt plugins are also in the repository: [*install/2026*](install/2026) and [*install/2027*](install/2027).

Replacing the file needs Illustrator fully closed — it holds the plugin open while running.

## Use

Everything is under *Object > Subgroup*.

| | |
| --- | --- |
| **Nest Down** | Adds a level of grouping *inside* the selection, including when the selection is an entire group. Anywhere else it makes the group Illustrator would make. |
| **Nest Up** | Adds that level *around* the selection instead. Same shape, different group object left outermost — which matters if the original carries an appearance. |
| **Align Group To Selected** | Select **one object inside a group**; its siblings move to meet it. Seven alignments, with combined-center between the horizontal and vertical triples. |
| **Nest Whole Groups** | Off, *Nest Down* declines a whole-group selection exactly as Illustrator does. On by default. |
| **Keep New Groups Open** | Leaves a new group expanded in the *Layers* panel. Off by default, matching vanilla. |

Commands gray out when they do not apply. *Align Group To Selected* needs exactly one child of one group selected — a whole group singles out nothing, and picks spread across two groups are ambiguous. Partial selection counts, so the *Direct Selection* tool works.

Ancestors of a new group are always re-expanded regardless of the toggle. Native grouping collapses the *topmost* ancestor rather than the new group, so artwork several levels down appears to vanish from the *Layers* panel. The exception is a selection that *Nest Down* hands to Illustrator's own *Group* command, because it spans several layers or holds only part of an object, such as one path of a compound path: Illustrator folds the panel its own way there, whatever the toggle says.

### Shortcuts

Every command is assignable under *Edit > Keyboard Shortcuts… > Menu Commands > Object > Subgroup*. *Nest Down* is the one worth a key: give it *Ctrl+G* and grouping starts working where Illustrator declines. What stays different is listed under [Limits](#limits). Illustrator will warn that *Ctrl+G* belongs to *Object > Group*; accepting is safe, and clearing the assignment restores stock behavior completely.

The plugin never touches your keyboard set itself — [it cannot, safely](docs/implementation-notes.md#the-shortcut-has-to-be-assigned-by-hand).

## Build

Visual Studio 2022 (*v143*) against the Illustrator 2026 or 2027 SDK. The project holds no machine-specific path, so give it the SDK location one of three ways: a */p:AISDK="&lt;path&gt;"* switch, an *AISDK* environment variable, or an untracked *plugin\AISDK.props*. With none set the build stops with a readable message.

```
msbuild plugin\Subgroup.vcxproj /p:Configuration=Release /p:Platform=x64 /p:AISDK="<path to SDK>"
```

The plugin is then *plugin\output\win\x64\Release\Subgroup.aip*. To build an edition for each Illustrator, name its year as well, one build after the other:

```
msbuild plugin\Subgroup.vcxproj /p:Configuration=Release /p:Platform=x64 /p:AIEdition=2026 /p:AISDK="<path to the 2026 SDK>"
msbuild plugin\Subgroup.vcxproj /p:Configuration=Release /p:Platform=x64 /p:AIEdition=2027 /p:AISDK="<path to the 2027 SDK>"
```

Each edition goes to a folder of its own, *plugin\output\2026\win\x64\Release* or *plugin\output\2027\win\x64\Release*. An SDK of another year is refused. Beside the plugin, the build writes *Subgroup.build.txt*, a record of the year, the plugin's hash, and the source it was built from.

The SDK is version-gated per suite, so a CS6 SDK cannot produce a plugin that loads into 30.7 — the v30 or v31 SDK from the Adobe Developer Console is required.

*tools\AboutHarness\build.cmd* builds the *About* dialog as a standalone executable, which is the only way to look at it outside Illustrator.

*tests\nest-down.ps1* checks which selections *Nest Down* groups itself and which it hands to Illustrator. It needs the SDK, but not Illustrator.

*tools\package.ps1* assembles both release archives in one call, taking the version from *VERSION*. It packs the plugins in *install\2026* and *install\2027*, so commit the source, build both editions, and copy each *Subgroup.aip* and *Subgroup.build.txt* there first. It refuses to run if either one is missing, belongs to the other year, or was built from another version or an older source.

## Limits

- A click on nested art still resolves to the outermost group. This changes structure, not what a selection means — the rule lives upstream of the commands, and [nothing can reach it](docs/why-illustrator-declines.md).
- Locked or hidden art cannot be reparented or moved. *Nest Down* stays silent about it, matching vanilla; *Align Group To Selected* skips those siblings.
- Objects inside different groups cannot be grouped together, nor can an object inside a group, or one path of a compound path, with an object outside it. Illustrator refuses them with an alert, and *Nest Down* passes them on to Illustrator, which answers the same way.
- While a text is being edited, *Nest Down* does nothing. End the editing first.
- *Nest Up* needs all selected objects to share one parent, and otherwise does nothing. *Nest Down* also groups objects from different layers, through Illustrator's own *Group* command.
- Windows x64 only as built. ARM64 configurations exist but are untested, as is macOS.

## Also here

- [*scripts/*](scripts) — an ExtendScript version, for anyone without the SDK. It does rebind *Ctrl+G*, which the plugin avoids.
- [Why Illustrator declines](docs/why-illustrator-declines.md) — what the restriction actually is, measured rather than guessed, and whether working around it costs anything.
- [Implementation notes](docs/implementation-notes.md) — four approaches that look like they should work and do not, and the API traps behind them.

## License

**GPL-3.0-or-later**, with an **Adobe Illustrator SDK linking exception** ([LICENSE](LICENSE), [LICENSE-EXCEPTION](LICENSE-EXCEPTION)).

The exception is load-bearing, not boilerplate: a release build compiles seven object files from Adobe's sample framework, under terms GPL section 10 forbids passing on. The repository itself vendors no Adobe code, and *scripts/* links nothing.

Vibecoded by [Vixen420](https://github.com/VulpesNexus) in September 2026. Copyright © 2026 Vixen420.
