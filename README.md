# lipstick-jolla-home matching reconstruction

Target: lipstick-jolla-home-qt5 1.27.18.4, Sailfish OS 5.2.0.23, armv7hl. GCC 13.4.0, Qt 5.6.3.

    tools/setup.sh          # fetch the originals, prepare tools
    tools/check.sh          # compare the helper programs with the originals
    tools/check-home.sh     # objdiff report for the AppBlacklist getter
    tools/check-home-units.sh  # rebuild the home units and their Qt metadata
    tools/calibrate.sh F    # rebuild F of open lipstick-qt5 and compare

Flags come from the debug info of Jolla's lipstick-qt5 build.

| Program | .text | Functions | Status |
|---|---|---|---|
| lipstick-security-ui-launcher | 368 | 1 | equal |
| lipstick-appsupport-ui | 1092 | 1 | equal |
| lipstick-security-ui-helper | 820 | 1 | 4 bytes short, register allocation |
| lipstick-drmhelper | 604 | 1 | same size, one block placed differently |
| lipstick-bluetooth-ui | 6648 | ~38 | - |
| lipstick-obex-ui | 25220 | ~73 | - |
| lipstick-windowprompt | 47440 | ~152 | - |
| lipstick-security-ui | 79608 | ~211 | - |
| libsailfishlipstickplugin | 122292 | 642 | 630 match, 12 differ |
| lipstick | 266624 | ~854 | Matching in progress |

Counts are unwind entries of the 5.1 build, so approximate. The plugin's
count is of the 5.2 build and includes inline functions and templates.

## Home executable

`tools/check-home-units.sh` uses Sailfish Qt 5.6.3 and GCC 13.4.0 with
default symbol visibility for the home units. It compares instructions
against the linked executable with relocation fields masked. The script
exits nonzero while any mapped function differs. Pass unit names to
check only those units.

| Unit | Status |
|---|---|
| AppBlacklist | Getter and mapped moc functions match. Constructor differs. |
| AppControl | All ten mapped entries and both Qt metadata tables match. |
| CoverControl | Setter differs. Other mapped functions match. |
| FileUtils | All mapped functions match. |
| JollaSystemInfo | Generated Qt dispatch matches. The three methods and the desktop-file helper differ. |
| Latch | All mapped functions match. |
| LocationStatus | 13 mapped entries match, including all moc methods. Seven differ. |
| Launcher matching | Command scoring and window predicate match. Command-line extraction and PID selection differ. |
| MruSortedModel | Generated Qt code and the insertion, move, and reset handlers match. Four methods differ. |
| MultiPointTouchDrag | 23 mapped entries match, including all moc methods. Seven differ. |
| NetworkTrafficMonitor | 37 mapped entries match, including all mapped moc methods. Six differ. |
| PersistentSwitcherModel | 18 mapped entries match, including constructors, accessors, data dispatch, and six moc entries. 17 differ. |
| SettingsBlocker | Six mapped entries match, including all moc methods. Five differ. |
| Shortcuts | Eight mapped entries match, including all moc methods. Four differ. |
| ShutterKeyHandler | Fourteen mapped entries match, including all moc methods. The enabled setter and event filter differ. |
| SwitcherModel | Window approval differs. Other mapped functions match. |
| TimedStatus | All mapped functions match. |
| WindowCache | 17 mapped entries match, including all moc methods. Six differ. |
| WindowType | All mapped functions match. |

The PersistentSwitcherModel, SwitcherModel, and JollaSystemInfo objects link with the
launcher-matching code. See below for the full executable build. FileUtils,
Latch, WindowType, launcher matching, and MRU and persistent model operations were
smoke-tested under armv7hl QEMU.

The check writes `build/home/functions.tsv` from the unwind table,
dynamic symbols, and manually named entries. It includes `main` at
`0x26b88`. Unwind entries indicate candidate addresses and can cover
more than one function. `tools/check-home.sh` also writes the getter's
objdiff report to `build/home/appblacklist-diff.json`.

The startup fragments in `src/home/startup.cpp` account for the cgroup
writes, QML search path, Wayland environment, translators, fake operator
context property, and compositor and home QML paths. They compile and
link against the SDK, and the Wayland environment assignments passed an
ARM QEMU check. These fragments have no standalone counterparts in the reference.
The reconstructed `main` calls them and constructs both D-Bus services.
The startup objects link into a relocatable ARM object. The executable
still needs the remaining QML registration and post-window service setup.
The reconstructed first-boot code derives the QML install flag from the
startup wizard marker, filters the saved shortcuts, schedules the startup
blanker, and updates the automatic PIN setting. It has been cross-compiled
and linked into the startup object. Runtime behavior remains unverified.

The two constructors immediately after Wayland setup are
`ScreenshotDBusService` at `0x5230c` and `StorageDeviceListener` at
`0x52c7c`. Both names come from RTTI reached through the vtable loads in
their constructors.

`StorageDeviceListener` builds and links with both UDisks signal handlers.
The generated string table and 43-word metadata table match the reference
byte for byte. Seven mapped entries, including the destructor aliases,
match with relocation fields masked. The constructor aliases, handlers,
and generated cast still differ. An ARM QEMU smoke test sent synthetic
drive and filesystem events and received the expected prompt on a private
D-Bus session.


`ScreenshotDBusService` builds and links against SDK libraries. All four
mapped moc functions and the destructor entries match with relocation
fields masked. The constructor, caller check, and screenshot slot differ.
ARM QEMU verified D-Bus registration by introspection on a private session.
The reconstructed slot uses a canonical parent-directory check for supplied
paths. Screenshot capture and notification behavior need runtime verification.

The QML registration code in `src/home/qmlregistration.cpp` links into the
startup executable with the reconstructed C++ types, including
PinQueryAgent. The registration source compiles with the ARM SDK. QML engine loading remains unverified.

ARM QEMU verified WindowCache orientation preference and cache fallback
with temporary cached files. Live item capture remains unverified.

ARM QEMU verified the LocationStatus transition from Off through
Acquiring to Fix using synthetic GeoClue signals on a private D-Bus
session. Provider discovery through installed configuration files remains
unverified.

ARM QEMU verified the reconstructed MultiPointTouchDrag activation,
positive delta, and reset for a synthetic three-finger vertical drag.
The gesture state machine still differs from the reference and the test
covers only the portrait path.

ARM QEMU verified the AppControl uninstall decision for a listed and an
unlisted desktop path using an isolated lipstick.conf fixture.

Shortcuts links with the reconstructed SettingsBlocker. An ARM QEMU
smoke test verified an empty shortcut configuration, the desktop suffix
check, and lookup of an absent launcher. The policy and modem transitions
remain unverified.

ARM QEMU verified the ShutterKeyHandler hold signal after a synthetic
resource grant and camera key press. Resource acquisition on a running
device remains unverified.

ARM QEMU verified the NetworkTrafficMonitor service prefix filter and
the download and upload activity timers using synthetic usage reports.
Registration and polling against a running ConnMan remain unverified.

The VoicecallAgent, its D-Bus adaptor, and the BlueZ interface build
against the ARM SDK. Twenty-three mapped entries match with relocation
fields masked, including the BlueZ interface's generated dispatch.
Nine mapped entries still differ. ARM QEMU verified that a D-Bus Dial
request on a private bus emits dialNumber with the supplied number.
Registration against BlueZ still needs runtime verification.

CoverActionModel builds with the SDK and registers as
`com.jolla.coveractions 0.1`. Sixteen mapped entries match with relocation
fields masked, including all seven generated Qt methods. Six mapped
methods still differ. The ARM QEMU smoke test verified role names, reset
notification, and bounds checking with an empty model. Action parsing
from a live Wayland surface and D-Bus dispatch remain unverified.

JollaNotificationListModel builds against the ARM SDK and replaces its
unresolved QML registration. Ten mapped entries match with relocation
fields masked, including notification ordering and all six generated Qt
methods. Eight mapped entries differ. ARM QEMU verified the filter
property round trip, positive and negative regular-expression filters,
and ID inclusion with synthetic notifications. The filter parser uses Qt’s
variant cast and accepts both map and hash inputs in the smoke test.
Incremental updates from
NotificationManager remain unverified.

NotificationGroup builds and links against the ARM SDK. Twenty-five
mapped entries match with relocation fields masked, including all 21
property change signals. Nine mapped entries differ. ARM QEMU verified
member properties, removal signal forwarding, and cleanup when a member
is destroyed. JollaNotificationGroupModel uses these groups in its object role.

JollaNotificationGroupModel compiles and links with NotificationGroup
and replaces the unresolved group model QML registration. Fourteen mapped
entries match with relocation fields masked and eighteen differ. ARM QEMU
verified grouping by application name, group identity across member
insertion and removal, and an SDK source reset. Synchronization currently
rescans source rows and defers move handling. The reference uses
range-specific handlers, and parity for live updates remains unverified.

SettingsUpdater is the post-window constructor at `0x4cc04`. Its
reconstruction embeds SettingsBlocker and initializes top-menu shortcut
settings from the reference defaults and blocked-entry list. Four mapped
Qt methods match with relocation fields masked and six mapped entries
differ. An ARM QEMU smoke test used a private D-Bus session and temporary
dconf storage to verify default initialization and preservation of a
user-curated shortcut list. Main constructs SettingsUpdater after LockScreen.

LauncherView and LockScreen each match all nine mapped entries with
relocation fields masked, including both constructor aliases and all
four generated Qt methods. LauncherView is wired into main immediately
after the home window appears. Both windows link into the relocatable ARM
startup object. Main constructs LockScreen at the fourth post-window
constructor position. Live QML loading remains unverified.

TopMenuWindow and EventsWindow are the second and third post-window
constructors. Both are now wired into main. All 14 mapped TopMenuWindow
entries and 13 EventsWindow entries match with relocation fields masked.
EventsWindow::loadTranslations differs. The five post-window constructors
through SettingsUpdater compile and link into the relocatable ARM startup
object. Live window loading, power-button signal delivery, and translation
installation remain unverified.

DiskSpaceWatcher is wired into main immediately after SettingsUpdater.
Eight mapped entries match with relocation fields masked, including all
four generated Qt methods. Eight entries differ. ARM QEMU verified
notification creation, deduplication across two synthetic disk warnings,
and removal after both paths returned to normal. The smoke test used
private D-Bus and temporary notification storage. Live kernel quota
warnings and startup quota discovery remain unverified.

OfonoErrorNotification is wired into main after DiskSpaceWatcher. Seven
mapped destructor and Qt entries match with relocation fields masked.
The constructor aliases and both signal callbacks differ. An ARM QEMU
smoke test constructed the service with notifications disabled and enabled
on a private bus with temporary dconf storage. Modem error publication and
clearing stale notifications against a running oFono remain unverified.

NfcAgent is wired into main after OfonoErrorNotification. Sixteen mapped
entries match with relocation fields masked, including both Icon
marshalling operators and all five mapped Qt entries. Nine mapped
entries differ. ARM QEMU introspected the exported NFC service on a
private system bus and verified all three tag methods and the smart-poster
icon structure. Tag presentation, unlock replay, and feedback from a
live NFC reader remain unverified.

USBModeAgent uses Lipstick's USBModeSelector context object. The reconstruction
recovers the per-mode notification body, urgency, feedback and category, plus
the preparation timer and daemon error lookup. The comparison reports seventeen
matches and five differences across its mapped source and moc symbols. The
preparation timer callback is four bytes larger than the reference. The error
handler matches with unchecked data relocations masked. Its local lookup
branches and icon string target have been verified. The USB UI has yet to
run on a compositor.

OpenFileAgent uses the compositor's launcher model for native dispatch and
support checks. The AppInfo registration helper is emitted out of line,
as in the shipped executable. The registration helper verifies after
excluding four bytes of inter-function padding. The list marshaller, metatype registration
and converter verify, including their string literals and metatype cache
references. The transient
D-Bus error filter verifies, including the startup error text. Each query
callback now handles its reply locally and reports an empty result on
failure. The availability callback is 624 bytes against 612 in the reference. The
launcher callback now copies each app record and calls the launcher item
constructor as in the reference. Both constructor variants and the app
list detach helper verify. AppSupportDBusClient queries com.jolla.apkd, emits resolved
launchers and support results, and supplies Android entries for the chooser.
Android selection constructs the launchIntent remote action. Launcher items now supply the title
and icon through the shipped accessor boundaries, and build the remote
action in a separate method. The action builder uses the shared map node
destructor and is 908 bytes against 856 in the reference. The accessors verify, and the OpenFileAgent
launch body is 704 bytes against 732 in the reference. Both Android
intent paths use the reference variant dictionary type on the D-Bus wire. An isolated ARM
QEMU probe verified the query signature, five-string launcher decoding and
support request ID against a private D-Bus service. The real apkd service,
handler ordering and chooser dispatch have yet to run on Sailfish. The
comparison reports twelve matching rows and fifteen differences for
OpenFileAgent, and six matches and four differences for AppSupportDBusClient.

Main now constructs HWKbdLayoutSwitcher and connects both notification
action signals to the compositor. The startup objects link together as an
ARM relocatable object. Eight mapped layout switcher functions match, and
three differ. Keyboard
handling and notification dispatch have yet to run on a compositor.

The reconstructed startup and PinQueryAgent now link into an ARM hard-float
PIE. Run `tools/build-home.sh` to compile the home sources and Qt-generated
objects and write `build/home/full/lipstick`. The shipped ELF supplies the
SDK dependency list. The executable is linked from the compiled source
objects and SDK libraries.

The SDK loader resolved the candidate's dependencies under QEMU user-mode.
PinQueryAgent tracks individual modems, waits up to 30 seconds for SIM
manager validity, and loads the shipped SIM insertion and removal dialog.
The D-Bus request path checks caller privileges and returns AccessDenied for
unauthorized callers. Modem initialization, modem removal, the SIM presence
check, and both destructor variants now match the reference. The candidate
has the reference QString at offset 0x2c, whose purpose remains unresolved.
Modem insertion and window close now match after checking the strings
loaded through their shared literal bases. Both constructor variants
verify, including their callback targets and configuration strings. The
ready, SIM-list, timeout, and SIM-presence connections also match their
generated dispatch functions. The enabled modem callback also verifies
after checking the aligned literal loads and their data. The subscriber
identity handler writes
the per-modem settings value as in the reference, with a remaining
instruction size difference. The SIM selector has the reference size,
with its first instruction difference in the PIN-type comparison.
Warning-window setup and the signal dispatch wrapper also still differ. Modem transitions, request
ordering and dialog behavior still need a running compositor.

Run `.venv/bin/python tools/compare-home.py > build/home/comparison.tsv`
after building to compare all mapped home functions and list known reference
entries without a function map. The report checks Thumb branch destinations
against known local addresses and SDK imports, including calls the assembler
resolved within a section. It also checks the bytes addressed by the
PC-relative string loads it recognizes. The offsets in `map/pc-strings`
identify additional Thumb instructions that load strings from a shared
base address. The comparator checks the string bytes before normalizing
each address offset. Entries marked complete account for every use
of the literal, so those relocations can be verified. Relative pointers
to Thumb functions are checked against the mapped destinations. The data
map supplies verified reference addresses for selected local objects. For a
trailing pool with one extra four-byte alignment instruction, the check
also requires that each decoded PC-relative load reach the same payload
after shifting the pool. It separates matches with
unchecked data relocations or unresolved branch targets from verified
matches. Rows count symbol aliases and candidate objects separately. Unwind
and dynamic symbols supply additional entry addresses from the stripped ELF,
and the inventory may miss entries that lack both.

The current object report has 1485 verified matches, 2 masked matches,
259 differences, and 97 known entries without a map. OfonoErrorNotification now
matches at all fourteen mapped rows with unresolved data fields masked.
Both constructor variants verify, including their configuration key and
Qt callback pointers. Startup now resides in the main translation unit, and the two notification
action callbacks match with one unchecked data relocation each. The ARM
main is 8,302 bytes against 8,612 in the reference. The first-boot logic
now shows the blanker while the setup marker is absent and computes
isRecentInstall from the marker age once it exists.

The comparator resolves the 17-byte QQmlListProperty prefix in the SDK
generated QML registration helpers before normalizing its address offset.
All seventeen mapped registration helpers now verify, including the
relocation for the shared prefix. The candidate uses out-of-line wrappers for these helpers
to preserve the call boundaries in the shipped executable.

Use `tools/compare-home.py --linked build/home/full/lipstick` with the same
Python environment to restrict the object comparison to definitions
identified in the linked executable. The check compares instructions and
resolves known branch destinations before selecting object definitions.
Byte-equivalent definitions can still produce multiple rows, and unchecked
relocations still count as masked. The regular build selects the matching
storage listener definitions for the three map helpers that also appear in
moc output.

The linked report has 1,573 verified rows, one match with masked relocation
fields, and 183 differences. Four mapped rows lack a linked candidate, and
58 known entries lack a map. Exported Qt helpers are mapped from the
reference symbol table, with separate addresses recorded for verified local
clones.

The comparator also verifies PC-relative references to the GOT base and
GOT slots identified by dynamic symbol relocations. It verifies mapped local
Thumb targets through fixed slots in the reference and relative relocations
in the PIE build. The comparator identifies C++ type information and
unambiguous primary vtables in the stripped reference using RTTI. The data
map identifies Qt metaobjects by class name and metacall or accessor address. Local data
slots without identified targets remain masked.

## Sailfish.Lipstick QML plugin

    tools/build-lipstickplugin.sh     # build the plugin into build/lipstickplugin/
    .venv/bin/python tools/compare-lipstickplugin.py    # compare every function

The sources in `src/lipstickplugin/` cover the whole plugin and link with
no undefined symbols. The compare tool pairs functions by symbol name.
`map/lipstickplugin-locals` lists the local ones, whose names it cannot
read from the original.

| Result | Functions |
|---|---|
| Match | 599 |
| Match with relocation fields masked | 31 |
| Differ | 12 |
| Missing | 0 |

The differing functions are eight in PeekFilter (touch and event handling,
state changes, region update, item change, orientation, two resize
handlers), two in BluetoothSystemAgent, the permission check in
LaunchManager, and the MouseTracker registration. They differ in register
choice, block order and inlining.

The Qt metadata and QML registrations are the same as the original's. In
ARM QEMU both plugins gave the same output when a QML engine created each
type, and for synthetic touch and mouse gestures on PeekFilter. Bluetooth
pairing and transfers, permission prompts, mouse detection through MCE
and compositor window properties need a device and remain unverified.

The code also compiles against Debian's Qt 5.15.8 with GCC 12, except for
the units that use BluezQt. Those need Sailfish's BluezQt: Debian's 5.103
lacks `Adapter::isConnected`, `Adapter::connectedChanged`,
`Manager::pairWithDevice` and the `KeyboardDisplay` agent capability.

## Licence

LGPL 2.1 only, see `LICENSE`. This covers the reconstructed sources here, not the packages from Jolla that
`tools/setup.sh` fetches for comparison.
