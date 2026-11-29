# MotionBridge workbench

The window follows the visual hierarchy studied in
[Fluent-Steam-Lua](https://github.com/huanyuejue/Fluent-Steam-Lua), whose WPF
views use transparent navigation/content, generous page margins, 28 px headings,
lightweight settings cards and shadows restricted to floating surfaces. MotionBridge
implements these design principles in its own Qt Quick components.

The default navigation is a 56 px icon rail, expandable to 172 px. A 40 px title
bar, 24/36 px page margins and a shared content header establish consistent
alignment. There is no opaque, bordered content backplate. Navigation and tabs
use restrained selection fills and accent indicators; hover transitions stay
short. Settings are a full page of aligned rows rather than a large popup.
Input, motion and output status share the footer. Output controls stay visible
on every page, including Settings.

The default window material is desktop Acrylic, applied through the public
Windows system-backdrop API. Settings also offers Mica and None;
`ui/windowMaterial` stores the selection independently of dark/light colors.
Legacy `solid` preferences normalize to Acrylic. None explicitly disables native
backdrops and popup blur and paints opaque windows, cards and fields. Solid
backgrounds also remain the automatic fallback. No restart is needed.
On unsupported systems, with transparency disabled, high contrast or energy
saver, the window uses its opaque theme. Native materials require Windows 11
22H2 or later. Menus use in-app blur and tint over the workbench; software
rendering falls back to solid surfaces. Content cards use subtle translucent
fills while keeping controls and text readable. Changing materials does not
alter output state or motion settings.

- **Overview** shows all six calculated motion signals and protected device targets,
  the active route and device output status. Linear and rotation axes are grouped
  side by side, with a consistent name/signal/target hierarchy. Missing fresh
  input is shown as a dash. Device targets are not measured hardware positions.
- **Motion source** contains Standard/Driven/Auto selection and participant choices.
  Contact parts are grouped by entrance, hands, feet and breasts. Mode switching,
  virtual-reference settings, the separate start-distance gate and Driven response
  parameters remain available under advanced settings. Hidden settings are retained.
- **Axis tuning** keeps six axes visible and edits one selected axis. Basic tuning,
  preferred travel/dynamic variation, return position, speed limits and linked-axis
  curves use the existing controller methods. A focused field commits before axis
  selection changes, so unfinished edits belong to the original axis.
- **Device connection** shows fields for the selected transport only. Reconnection,
  output cadence and soft start are retained. Target arrival settings appear for
  Intiface. Wi-Fi is never presented as proof that a remote device is online.

Output enable/stop and center/disarm remain visible across pages. Display settings
collect language, appearance, scale and updates in aligned settings rows. The independent 3D preview keeps
its primary-screen placement, scaling and always-on-top controls.

The preview has a separate camera toolbar, front/side/top presets, grid toggle
and six device-target readouts. Input freshness and output state come from the
controller; targets are explicitly identified as calculated values, not feedback.
Camera controls only affect the view. Existing geometry and six-axis transforms
are preserved. A three-level neutral palette separates the graphite base, matte
shell and lighter case/steel links. Desaturated teal is restricted to the small
joints. Physical material colors are shared by light/dark themes; neutral studio
lighting and the background adapt, with restrained highlights and no emissive
materials. Offline D3D11 WARP renders check the actual 3D geometry in both themes
without a desktop window or device connection.

Preferences keep their existing settings keys and semantics. Preferred travel is
an amplification goal; device output range is a separate boundary. This UI change
does not alter sampling, contact admission, motion calculations or device timing.

Shared colors, typography and controls live in `WorkbenchTheme.qml`,
`WorkbenchControls.qml` and `WorkbenchChoiceBox.qml`. Popup delegates keep their
own bound component context. Qt Quick Controls uses the bundled FluentWinUI3
style as its base; workbench colors and layouts are explicitly styled for both
themes. Navigation and action icons use Microsoft Fluent System Icons (MIT);
the application mark remains a separate bridge motif. The Windows icon includes
ten raster sizes. All six axis selectors stay above the detail scroll area;
narrow windows use three columns. Basic and travel settings align descriptions
on the left and bounded controls on the right.
Icon slots have fixed square dimensions: 20 px for actions/navigation, 16 px
for captions/chevrons and 24 px for setting rows. SVGs stay centered inside
their slots. Expanded and collapsed navigation retain the same icon centerline;
expanded preview navigation aligns its icon and label with the other entries.
Caption buttons center a fixed-size icon rather than stretching its container.
Caption hit areas occupy the full 40 px title bar and reach the window's right
edge. The preview only has pin and close actions. The navigation toggle fills
the expanded rail while keeping its glyph on the shared icon centerline.
Custom buttons and dropdowns use Qt Quick Templates to avoid inheriting a
second native focus frame or style padding. Mouse selection uses hover/pressed
fills; the custom keyboard focus indicator remains. Dropdown padding is explicit
on all four edges, so even a single Automatic row has its full 36 px height.
All ten dropdown entry points share that implementation; empty models show an
unavailable row, and popups keep an 8 px window margin. Numeric steppers and
sliders accept mouse-wheel changes using their configured steps and limits;
the numeric Wi-Fi port field does so as well. Non-numeric text fields leave
wheel events to their surrounding scroll view.
Pages scroll vertically when needed, without resizing
the main window or shrinking text. The unused legacy `AxisCard.qml` is retained in
the source tree for reference and is not loaded by the application.

## Focused validation

`workbench_ui_tests` uses a mock controller and never contacts physical devices.
It checks passive page construction, focused edits across axis changes, endpoint
retention and port validation, participant selection, contact-part indices and
responsive forms. It also captures representative dark/light layouts.

Build the application and run `ctest -R '^workbench_ui_tests$' --output-on-failure`.
The QML test log is written to `workbench-ui-results.txt` in the build directory.
Real-game signal accuracy and physical-device behavior require separate runtime
evidence; passing layout checks does not establish either.
Offscreen renders exercise the complete real-controller window and its solid
fallback. They do not prove that native Acrylic/Mica or GPU blur looks correct
on the user's desktop.
