# 1642. `std.app` notifications: an app posts a system notification through `lines()`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.45` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0838](0838-std-app-native-windows.md); follows [ADR 0982](0982-std-app-clipboard-line.md)
- **Requested by:** Lyric Studio's AIL port (`kksimp/Lyric-Studio`): Settings' "Allow Notifications" and the render queue's "finished" notice, which the Swift app posts with `UNUserNotificationCenter`.

## Context

An app that runs long jobs (a render queue overnight) needs to say when they end while the user is in another app. `std.app` has no way to reach the system's notifications, and an app cannot tell whether its host could show one.

## Decision

An app sends `{"v":1,"t":"notify","title":T,"body":B}` through `lines()` (std.app.21); `app.notify(title, body)` builds it. `{"v":1,"t":"notify_ask"}` (`app.notify_ask()`) asks for permission where the system needs it. `start` carries `"notify":true` when the host can post (`Event.notify`, default `false`).

- macOS: `UNUserNotificationCenter`, when the host runs from its `.app` bundle (macOS refuses otherwise); `notify_ask` is `requestAuthorization([.alert, .sound])`. The same code as Lyric Studio's Swift `Notifier`. A center delegate shows the banner while the app is in front too (added 2026-12-22; macOS hides it otherwise).
- Linux: `notify-send` (libnotify) when it is on the `PATH`, started without waiting.
- Windows: one `NotifyIcon` balloon, which Windows 10 and 11 show as a toast; no permission step.

## Rejected alternatives

- **A `trait App` method `notice(self) Notice?`** like `popup` or `pick`. A notification is an action at an instant, not state the view carries; a line fits, as `clipboard` does.
- **A `notify` event answering `notify_ask` with granted or denied.** A new `EventKind` breaks every exhaustive match on it, and the Swift app ignores the answer too; macOS's own settings show and change the permission.
- **libnotify or `GNotification` linked into the Linux host.** `GNotification` needs a registered `GApplication` with a D-Bus name; linking libnotify adds a build dependency for one call. `notify-send` ships with the same library on desktops that have a notification daemon.
- **Windows toast through WinRT (`ToastNotificationManager`).** Needs an AppUserModelID registered with a Start menu shortcut; the balloon shows as a toast without one and builds with the `csc.exe` Windows ships.

## Consequences

Two line kinds, one `start` field and two std functions. A program must not depend on a notification being seen: hosts that cannot notify ignore the lines and say so in `start`.
