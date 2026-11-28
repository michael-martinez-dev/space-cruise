# Space Cruise MVP 2

An offline endless survival game: steer past asteroids, collect fuel from planets,
and choose how fast to fly. Higher speed earns points faster; the minimum speed
rises with score. Three lives. Local best score. Quick replay.

C++20 / SFML 3.1.0, Windows, Linux and portrait Android. Implementation candidate:
**physical-phone, native Windows, clean-install and release acceptance gates remain
open**. See [progress](docs/PROGRESS.md), [bug register](docs/BUGS.md) and
[build instructions](docs/BUILD.md).

Desktop arrows steer/change speed; Space pauses/resumes; Enter plays/resumes;
R restarts from pause/game over; M returns to menu; Escape pauses or navigates back.
Mouse/touch buttons operate all menus. Android: left/right swipes change heading
one step, up/down change speed. Tap II to pause. Back pauses/navigates; Resume is
explicit after returning from the background.

```sh
cmake --preset desktop
cmake --build --preset desktop
ctest --preset desktop
./build/desktop/space-cruise
```
or use the Makefile
```sh
make deps # (assuming Debian-based)
# then
make build
./build/desktop/space-cruise
# or 
make run
```

[Android build, installation and device checklist](docs/ANDROID.md) ·
[architecture decisions](docs/ARCHITECTURE.md) · [release procedure](docs/RELEASE.md).

Current tuning: speed cap 42. The Jupiter-like planet grants 25 fuel; Saturn-like planet grants
10 and is slightly more common (55% of fuel planets). Both are single-use and cap
fuel at 100.
