street12-nx: FIFA Street (2012, Xbox 360) on the Nintendo Switch, rebased on the reNut ultimate base
=====================================================================================================

A ReXGlue static recompilation of FIFA Street's three modules (the launcher default.xex, the game fifadllzf.xex.dll
and World Tour's FootballCompEngzf.xex.dll), on renut_nx_ultimate_base (docs/ultimate-sync.md names the revision):
its SDK fork, its post-codegen CPU passes and reNut's Direct3D-level renderer on plume's deko3d back end. Your own game
files are needed; nothing of the game is in this package except the recompiled code.

Credits: reNut's renderer by masterspike52 (its author permits its reuse in these ports), the reNut ultimate base and
the ports whose work it carries (THIRD_PARTY_NOTICES.md, docs/ultimate-fixes.md), the earlier Street12-NX port (its
game layer), nx-mod's rexglue-sdk-nx (the module linking), the FIFA Street Android source (function boundaries, MIT).
GPL-3.0 where the sources are.

Two layouts in this package
---------------------------
COPY_TO_SD_test/switch/street12-nx-ultimate/      the TEST install, a folder of its own beside your installed game:
    street12-nx-ultimate.nro                      the program (start it from the Homebrew Menu: a launcher that gives
                                                  no path makes the NRO fall back to /switch/street12-nx/)
    street12-nx.toml                              settings: reads the game files of your install,
                                                  /switch/street12-nx/GameData (read only), and keeps its own
                                                  profiles, shader cache and logs in this folder. Your installed
                                                  game, its saves and its settings are not touched.
    configs/                                      the other tomls (see "The tomls")

COPY_TO_SD_release_layout/switch/street12-nx/     the same NRO under the last release's folder and name
    street12-nx.nro, street12-nx.toml, configs/   only after the test, if you decide to replace the release:
                                                  keep your old street12-nx.nro first. Your GameData/ and the
                                                  profiles in street12-nx/ stay where they are and keep working.

The tomls
---------
The settings are compiled into the NRO (app/street12_switch_defaults.toml in the source), and it reads one file over
them: street12-nx.toml beside it. A toml under any other name does nothing, so to use one of these, copy it over
street12-nx.toml (in the test folder, keep its game_data_root line: street12-nx_isolated.toml has it).
    street12-nx.toml           the shipped settings, with the test session's logs on (logs/rex/: please send it back)
    street12-nx_isolated.toml  the same, for the test folder (the game files read from your install)
    street12-nx_play.toml      the shipped settings exactly: logs, profilers and diagnostics off
    street12-nx_ab.toml        the test toml with an in-run A/B of the renderer's options, 30 s halves, and a control
                               target that does nothing (its halves show the noise)

street12-nx.elf and source_<commit>.tgz map a console profile to source lines.
