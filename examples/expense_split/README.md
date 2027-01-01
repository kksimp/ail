# Split the bill

A window app: type who paid and how much, and it shows who owes whom.

![The app's window](screenshot.png)

One command builds the window host and opens the app:

| System | Command, from the repository root |
|---|---|
| macOS | `tools/app-host/macos/run.sh examples/expense_split/main.ail` |
| Linux | `tools/app-host/linux/run.sh examples/expense_split/main.ail` |
| Windows | `tools\app-host\windows\run.ps1 examples\expense_split\main.ail` |

macOS needs the Xcode command line tools; Linux installs GTK 3 with `apt-get` if it is missing;
Windows needs nothing extra. The screenshot is from Linux.

`./ail test examples/expense_split/main.ail` drives the app with button presses and no window.
With no host built, `./ail run examples/expense_split` prints the screen as text:

```text
column
  row
    <> #who (Who paid?)
    <> #amount (How much?)
    [Add] #add
  canvas #chart 380.0x82.0 ops=10
    fill 0.0,0.0 380.0x82.0 ffffff
    str 4.0,7.0 "Ada" mono 13.0 444444
    fill 80.0,4.0 220.0x18.0 3b82f6
    str 306.0,7.0 "90.00" mono 13.0 444444
    str 4.0,33.0 "Grace" mono 13.0 444444
    fill 80.0,30.0 73.33333333333333x18.0 3b82f6
    str 159.33333333333331,33.0 "30.00" mono 13.0 444444
    str 4.0,59.0 "Linus" mono 13.0 444444
    fill 80.0,56.0 36.666666666666664x18.0 3b82f6
    str 122.66666666666666,59.0 "15.00" mono 13.0 444444
  "Grace pays Ada 15.00"
  "Linus pays Ada 30.00"
```
