# Themes folder

Every theme (a ProBoard "language") can live in its own folder under one
themes folder, as Mystic keeps its themes:

```
<Themes>\NAME\NAME.PBL     the language file (prompts, settings)
<Themes>\NAME\NAME.TXT     its text copy (PB-X keeps the two in step)
<Themes>\NAME\MENUS\       menus
<Themes>\NAME\TXTFILES\    screens
<Themes>\NAME\QUEST\       questionnaires (if any)
```

* **The themes folder** is `PBX.INI [Themes] Folder` (pbxcfg Shift-F4, PB-X
  Settings, "Themes folder").  Empty = `LANG` in the system folder; a name
  without a drive is under the system folder.  It is the only place a path
  is set.
* **A theme's menu / text / questionnaire path** (pbxcfg language editor):
  * empty: `MENUS`, `TXTFILES`, `QUEST` in the theme's folder (only if the
    folder exists),
  * a folder name (e.g. `TEXT`): that folder inside the theme's folder,
  * a full path (`C:\...`): used as it is (as before).
* **NAME.PBL** is looked for in the theme's folder first, then in the system
  folder (the old place), so existing setups keep working.  pbxcfg saves it
  back where it was read from.
* The language lists (the login picker, function 69, pbxcfg) show the
  languages of both places.
* Fallback (a theme's "Falls back to") works the same with either layout;
  the system's own MENUS / TXTFILES (CONFIG.PRO) stay the last fallback.

## Prompts a language doesn't have

A language's `NAME.TXT` doesn't need every prompt. A prompt number that isn't in
the file (a gap, or past the end) is taken from, in order:

1. the language it falls back to (`FallsBackTo` in `[Language]`, "Falls back
   to" in pbxcfg), then that one's fall-back, and so on;
2. PB-X's built-in default for its own prompts (400 and up);
3. ProBoard's default language, `DEFLANG.PB`.

A prompt that *is* in the file with empty text stays empty (ProBoard uses that
to hide a prompt). In pbxcfg a missing prompt shows the default; it stays
"missing" when saved unless you edit it.

## The theme picker before login

`PBX.INI [Themes] Picker = Built-in` (pbxcfg: PB-X Settings > Theme picker before login), with `Ask = Yes`, shows PB-X's own picker after the bot check. Then comes INTRO of the picked theme, unless that theme's name prompt (000) shows a screen of its own (`|DFname|`), and the name prompt. With `Picker = PEX` (the default) `_LOGIN.PEX` shows its list as before; with `Built-in`, `_LOGIN.PEX` isn't run and PB-X asks for the name itself.

- The frame: display file `THEMEHDR` (or `Header`) from the system's default theme.
- The list: the `Theme` lines in order (every theme when there are none), hotkeys 1-9 then A-Z, at `ListRow` / `ListColumn`, `ListWidth` wide, colours `BarColor` / `BarHighColor` (PC attributes). Up/Down move the bar, a hotkey or Enter picks, Esc keeps the default. `Prompt`, when set, is shown under the list.
- The preview: each theme's own `THEMEPRV` (or `Preview`) from its TXTFILES, shown again when the bar moves; use cursor codes so it only paints the right half. `THEMEPRV.C132.ANS` for callers 132+ columns wide; callers narrower than 80 columns, and plain-text callers, get the list only (hotkeys, no bar).
- The choice is used for the rest of the call and saved as the user's theme at login (new users aren't asked again). The bar starts on the system default theme: the caller isn't known yet.
- Not shown to rlogin callers.

## A screen for each message group
When a caller changes message group (menu function 75 or in the message
centre), PB-X shows `MGROUP<n>` from the theme's TXTFILES, or else the file
named after the group (letters and digits: group "fsxNet" = `FSXNET.ANS`).
If there is neither, nothing is shown.
