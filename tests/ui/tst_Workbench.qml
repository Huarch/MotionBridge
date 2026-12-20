import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtTest
import "../../qml"

Pane {
    id: surface
    width: 1000; height: 680
    padding: 0
    font.family: testFont.name
    font.pixelSize: 13
    FontLoader { id: testFont; source: Qt.platform.os==="windows" ? "file:///C:/Windows/Fonts/segoeui.ttf" : "" }
    background: Rectangle { color: palette.background }
    WorkbenchTheme { id: palette }
    QtObject {
        id: stub
        property bool streamConnected: false
        property bool armed: false
        property bool monitoring: false
        property var runtimeDiagnostics: ({inputRateHz: 50, inputGapMs: 12, timelineDelayMs: 10,
            axialCm: 13.8, radialCm: 1.2, twistDeg: 8, rollDeg: 7, pitchDeg: -12,
            rotationValid: true, contactValid: true, contactReason: "ok", lastCommand: "L05000I020"})
        function set_runtime_diagnostics_enabled(enabled) { monitoring = enabled }
        property string motionState: "idle"
        property string actionName: ""
        property string outputStatus: "Output disarmed"
        property string outputMode: "wifi"
        property string referenceParticipant: ""
        property var referenceParticipants: [{key:"",label:"Automatic"},{key:"hound",label:"Hound"}]
        property var contactRouting: ({})
        property var contactRoutingStatus: ({mode:"IDLE",reason:"missing_input",drivenTargets:[{key:"alet",label:"Alet"},{key:"erika",label:"Erika"}]})
        property var rawAxes: [.5,.5,.5,.5,.5,.5]
        property var deviceAxes: [.5,.5,.5,.5,.5,.5]
        property var axisOutputSettings: []
        property var axisGains: [1,1,1,1,1,1]
        property var axisMinimums: [0,0,0,0,0,0]
        property var axisMaximums: [1,1,1,1,1,1]
        property var axisTravelPreferences: []
        property var axisTravelStatuses: []
        property bool safetyDistanceEnabled: false
        property real safetyDistanceCm: 10
        property bool rotationFlipGuardEnabled: true
        property real rotationFlipGuardThresholdDeg: 60
        property bool axialSpanOverrideEnabled: false
        property real axialSpanOverrideCm: 18
        property string wifiHost: "tcode.local"
        property int wifiPort: 8000
        property string usbPort: "COM7"
        property var usbPorts: ["COM7","COM8"]
        property string intifaceUrl: "ws://127.0.0.1:12345"
        property bool autoReconnect: true
        property int outputRateHz: 50
        property bool softStartEnabled: true
        property int softStartDurationMs: 800
        property real outputSmoothing: 0
        property bool intifaceTargetTimeAutomatic: true
        property int intifaceTargetTimeMs: 50
        property var calls: []
        function record(kind,axis,value) { let next=calls.slice();next.push({kind:kind,axis:axis,value:value});calls=next }
        function settings(axis,key,value) { let next=axisOutputSettings.slice();next[axis]=Object.assign({},next[axis]);next[axis][key]=value;axisOutputSettings=next;record(key,axis,value) }
        function preference(axis,key,value) { let next=axisTravelPreferences.slice();next[axis]=Object.assign({},next[axis]);next[axis][key]=value;axisTravelPreferences=next;record(key,axis,value) }
        function set_axis_gain(axis,value) { let next=axisGains.slice();next[axis]=value;axisGains=next;record("gain",axis,value) }
        function set_axis_offset(axis,value) { settings(axis,"offset",value) }
        function set_axis_range(axis,minimum,maximum) { let low=axisMinimums.slice(),high=axisMaximums.slice();low[axis]=minimum;high[axis]=maximum;axisMinimums=low;axisMaximums=high;record("range",axis,[minimum,maximum]) }
        function set_axis_output_enabled(axis,value) { settings(axis,"axisEnabled",value) }
        function set_axis_inverted(axis,value) { settings(axis,"inverted",value) }
        function set_axis_return_position(axis,value) { settings(axis,"returnPosition",value) }
        function set_axis_speed_limit_enabled(axis,value) { settings(axis,"speedEnabled",value) }
        function set_axis_speed_limit(axis,value) { settings(axis,"maxSpeed",value) }
        function set_axis_smart_limit_enabled(axis,value) { settings(axis,"smartLimitEnabled",value) }
        function set_axis_smart_limit_input(axis,value) { settings(axis,"smartLimitInputAxis",value) }
        function set_axis_smart_limit_mode(axis,value) { settings(axis,"smartLimitMode",value) }
        function set_axis_smart_limit_target(axis,value) { settings(axis,"smartLimitTargetValue",value) }
        function set_axis_smart_limit_curve(axis,li,lf,ui,uf) { let next=axisOutputSettings.slice();next[axis]=Object.assign({},next[axis],{smartLimitLowerInput:li,smartLimitLowerFactor:lf,smartLimitUpperInput:ui,smartLimitUpperFactor:uf});axisOutputSettings=next;record("curve",axis,[li,lf,ui,uf]) }
        function set_axis_preferred_travel_enabled(axis,value) { preference(axis,"enabled",value) }
        function set_axis_preferred_travel_range(axis,minimum,maximum) { let next=axisTravelPreferences.slice();next[axis]=Object.assign({},next[axis],{preferredMinimum:minimum,preferredMaximum:maximum});axisTravelPreferences=next;record("preferenceRange",axis,[minimum,maximum]) }
        function set_l0_dynamic_travel_enabled(value) { preference(0,"dynamicEnabled",value) }
        function set_l0_dynamic_travel_strength(value) { preference(0,"dynamicStrength",value) }
        function reset_axis_travel_learning(axis) { record("resetTravel",axis,0) }
        function set_contact_routing(changes) { contactRouting=Object.assign({},contactRouting,changes);record("routing",-1,changes) }
        function set_reference_participant(value) { referenceParticipant=value;record("reference",-1,value) }
        function set_safety_distance_enabled(value) { safetyDistanceEnabled=value;record("distanceEnabled",-1,value) }
        function set_safety_distance_cm(value) { safetyDistanceCm=value;record("distance",-1,value) }
        function set_rotation_flip_guard_enabled(value) { rotationFlipGuardEnabled=value;record("flipGuardEnabled",-1,value) }
        function set_rotation_flip_guard_threshold_deg(value) { rotationFlipGuardThresholdDeg=value;record("flipGuardThreshold",-1,value) }
        function set_axial_span_override_enabled(value) { axialSpanOverrideEnabled=value;record("axialSpanEnabled",-1,value) }
        function set_axial_span_override_cm(value) { axialSpanOverrideCm=value;record("axialSpanCm",-1,value) }
        function set_output_mode(value) { outputMode=value;record("transport",-1,value) }
        function set_wifi_endpoint(host,port) { wifiHost=host;wifiPort=port;record("wifi",-1,[host,port]) }
        function set_usb_port(value) { usbPort=value;record("usb",-1,value) }
        function set_intiface_url(value) { intifaceUrl=value;record("intiface",-1,value) }
        function set_auto_reconnect(value) { autoReconnect=value;record("reconnect",-1,value) }
        function refresh_usb_ports() { record("refresh",-1,0) }
        function set_output_rate_hz(value) { outputRateHz=value }
        function set_soft_start_enabled(value) { softStartEnabled=value }
        function set_soft_start_duration_ms(value) { softStartDurationMs=value }
        function set_output_smoothing(value) { outputSmoothing=value;record("smoothing",-1,value) }
        function apply_feel_preset(preset) { record("preset",-1,preset) }
        function set_intiface_target_time_automatic(value) { intifaceTargetTimeAutomatic=value }
        function set_intiface_target_time_ms(value) { intifaceTargetTimeMs=value }
    }
    StackLayout {
        id: pages
        anchors.fill: parent
        RuntimePage { id: overview; controller: stub; theme: palette }
        SourcePage { id: source; controller: stub; theme: palette }
        AxesPage { id: axes; controller: stub; theme: palette }
        DevicePage { id: device; controller: stub; theme: palette }
    }
    Component { id: dropdownFixture; WorkbenchChoiceBox { width: 240; height: 36 } }
    TestCase {
        name: "Workbench"
        when: windowShown
        function init() {
            surface.width=1000;surface.height=680;palette.dark=true
            pages.currentIndex=0;axes.selectedAxis=0
            stub.axisGains=[1,1,1,1,1,1];stub.axisMinimums=[0,0,0,0,0,0];stub.axisMaximums=[1,1,1,1,1,1]
            let outputs=[],preferences=[],statuses=[]
            for(let i=0;i<6;++i){outputs.push({axisEnabled:true,returnPosition:.5,inverted:false,speedEnabled:true,maxSpeed:4,smartLimitEnabled:false,smartLimitMode:"value",smartLimitInputAxis:0,smartLimitTargetValue:.5,smartLimitLowerInput:.25,smartLimitLowerFactor:1,smartLimitUpperInput:.9,smartLimitUpperFactor:0});preferences.push({enabled:false,preferredMinimum:15,preferredMaximum:85,maximumGain:4,dynamicEnabled:false,dynamicStrength:25});statuses.push({state:"disabled",automaticGain:1})}
            stub.axisOutputSettings=outputs;stub.axisTravelPreferences=preferences;stub.axisTravelStatuses=statuses
            stub.contactRouting={mode:"auto",enabledParts:[true,true,true,true,true,true,true,true,true],drivenTargetParticipant:"",maximumDistanceCm:15,virtualReferenceLengthCm:14,drivenDistanceCm:150,lostSeconds:1,confirmSeconds:.25,minimumHoldSeconds:1,rest:[.5,.5,.5,.5,.5,.5],displacement:[.2,.2,.2,.2,.2,.2],follow:[.5,.5,.5,.5,.5,.5],spring:[20,20,20,20,20,20],dampingPosition:1,dampingRotation:1,displacementLimit:1,maximumSpeed:4,boundaryStart:.8,boundaryStrength:1}
            stub.outputMode="wifi";stub.wifiPort=8000;stub.streamConnected=false
            findChild(axes,"axisEditor").sectionIndex=0
            wait(30);stub.calls=[]
        }
        function test_01_pages_do_not_write_settings_on_open() {
            for(let i=0;i<4;++i){pages.currentIndex=i;wait(10)}
            compare(stub.calls.length,0)
            pages.currentIndex=0
            compare(findChild(overview,"motionSignal0").text,"—")
        }
        function test_02_focus_commit_stays_on_original_axis() {
            pages.currentIndex=2;wait(30)
            const editor=findChild(axes,"axisEditor")
            const gain=findChild(editor,"axisGain")
            const input=findChild(gain,"numberInput")
            mouseClick(input,input.width/2,input.height/2);input.text="2.50"
            const last=findChild(axes,"selectAxis5")
            mouseClick(last,last.width/2,last.height/2)
            compare(axes.selectedAxis,5);compare(stub.axisGains[0],2.5);compare(stub.axisGains[5],1)
            compare(gain.value,1)
            gain.valueModified(1.75)
            compare(stub.axisGains[5],1.75);compare(stub.axisGains[0],2.5)
            editor.sectionIndex=2;wait(10)
            findChild(editor,"axisReturnPosition").valueModified(62)
            compare(stub.axisOutputSettings[5].returnPosition,.62)
            compare(stub.axisOutputSettings[0].returnPosition,.5)
            findChild(editor,"smartCurve0").valueModified(30)
            compare(stub.axisOutputSettings[5].smartLimitLowerInput,.3)
            compare(stub.axisOutputSettings[0].smartLimitLowerInput,.25)
        }
        function test_03_transports_preserve_endpoints_and_validate_port() {
            pages.currentIndex=3;wait(20)
            verify(findChild(device,"wifiFields").visible)
            verify(!findChild(device,"usbFields").visible)
            verify(!findChild(device,"intifaceFields").visible)
            const port=findChild(device,"wifiPort")
            port.text="invalid";port.editingFinished();compare(stub.wifiPort,8000)
            port.text="9000";port.editingFinished();compare(stub.wifiPort,9000)
            const intiface=findChild(device,"transport_intiface")
            mouseClick(intiface,intiface.width/2,intiface.height/2);wait(10)
            verify(!findChild(device,"wifiFields").visible);verify(findChild(device,"intifaceFields").visible)
            const wifi=findChild(device,"transport_wifi")
            mouseClick(wifi,wifi.width/2,wifi.height/2);wait(10)
            compare(stub.wifiPort,9000);compare(stub.wifiHost,"tcode.local")
        }
        function test_04_source_selection_and_responsive_forms() {
            pages.currentIndex=1;wait(20)
            const leftFoot=findChild(source,"contactPart6")
            mouseClick(leftFoot,leftFoot.width/2,leftFoot.height/2)
            compare(stub.contactRouting.enabledParts[6],false)
            for(let i=0;i<9;++i)if(i!==6)compare(stub.contactRouting.enabledParts[i],true)
            const mode=findChild(source,"driveMode_driven")
            mouseClick(mode,mode.width/2,mode.height/2);wait(10)
            compare(stub.contactRouting.mode,"driven")
            verify(!findChild(source,"referenceParticipantField").visible)
            verify(findChild(source,"drivenCharacterField").visible)
            const character=findChild(source,"drivenCharacterField")
            mouseClick(character,character.width/2,character.height/2)
            tryCompare(character.popup,"visible",true)
            keyClick(Qt.Key_End);keyClick(Qt.Key_Return)
            compare(stub.contactRouting.drivenTargetParticipant,"erika")
            const advanced=findChild(source,"sourceAdvanced")
            mouseClick(advanced,advanced.width/2,advanced.height/2);wait(10)
            const length=findChild(source,"virtualReferenceLengthField")
            length.valueModified(18);compare(stub.contactRouting.virtualReferenceLengthCm,18)
            surface.width=390;wait(30)
            verify(length.width>100);verify(length.width<390)
            const point=length.mapToItem(source,0,0)
            verify(point.x>=0);verify(point.x+length.width<=source.width+1)
            compare(stub.contactRouting.confirmSeconds,.25)
            compare(stub.contactRouting.minimumHoldSeconds,1)
        }
        function test_05_layout_snapshots() {
            pages.currentIndex=0;wait(30)
            surface.grabToImage(result=>result.saveToFile("workbench-overview-dark.png"));wait(100)
            pages.currentIndex=2;wait(20)
            surface.grabToImage(result=>result.saveToFile("workbench-axes-dark.png"));wait(100)
            surface.width=760;palette.dark=false;wait(30)
            const editor=findChild(axes,"axisEditor")
            verify(editor.width>350)
            const maximum=findChild(editor,"axisOutputMaximum")
            const point=maximum.mapToItem(editor,0,0)
            verify(point.x+maximum.width<=editor.width+1)
            surface.grabToImage(result=>result.saveToFile("workbench-axes-narrow-light.png"));wait(100)
        }
        function test_06_axis_selectors_stay_visible_while_details_scroll() {
            pages.currentIndex=2;surface.width=760;surface.height=310
            const editor=findChild(axes,"axisEditor")
            editor.sectionIndex=2;wait(30)
            const last=findChild(axes,"selectAxis5")
            const before=last.mapToItem(surface,0,0)
            const details=findChild(axes,"axisDetailsScroll")
            verify(details.contentItem.contentHeight>details.height)
            details.contentItem.contentY=80;wait(10)
            compare(last.mapToItem(surface,0,0).y,before.y)
            for(let i=0;i<6;++i){
                const button=findChild(axes,"selectAxis"+i)
                const point=button.mapToItem(surface,0,0)
                verify(point.y>=0 && point.y+button.height<=surface.height)
            }
            mouseClick(last,last.width/2,last.height/2)
            compare(axes.selectedAxis,5)
            compare(details.contentItem.contentY,0)
        }
        function test_07_numeric_wheel_uses_steps_and_limits() {
            pages.currentIndex=2;wait(20)
            const gain=findChild(axes,"axisGain")
            mouseWheel(gain,gain.width/2,gain.height/2,0,120)
            compare(stub.axisGains[0],1.05)
            gain.valueModified(4)
            mouseWheel(gain,gain.width/2,gain.height/2,0,120)
            compare(stub.axisGains[0],4)
            mouseWheel(gain,gain.width/2,gain.height/2,0,-120)
            compare(stub.axisGains[0],3.95)
            const slider=findChild(axes,"axisGainSlider")
            mouseWheel(slider,slider.width/2,slider.height/2,0,-120)
            verify(stub.axisGains[0]<3.95)
            pages.currentIndex=3;wait(20)
            const port=findChild(device,"wifiPort")
            mouseWheel(port,port.width/2,port.height/2,0,120)
            compare(stub.wifiPort,8001)
            port.text="1";port.editingFinished()
            mouseWheel(port,port.width/2,port.height/2,0,-120)
            compare(stub.wifiPort,1)
        }
        function test_08_shared_dropdown_empty_single_and_long_models() {
            const dropdown=createTemporaryObject(dropdownFixture,surface,{x:40,y:40,theme:palette})
            verify(dropdown!==null)
            for(const count of [0,1,7,20]) {
                let entries=[];for(let i=0;i<count;++i)entries.push("Entry "+i)
                dropdown.model=entries;dropdown.forceActiveFocus();dropdown.popup.open()
                tryCompare(dropdown.popup,"visible",true)
                tryCompare(dropdown.popup.contentItem,"contentHeight",count*36)
                compare(dropdown.popup.topPadding,6);compare(dropdown.popup.bottomPadding,6)
                compare(dropdown.popup.contentItem.height,Math.min(288,Math.max(36,count*36)))
                const scrollbar=dropdown.popup.contentItem.ScrollBar.vertical
                compare(scrollbar.policy,ScrollBar.AsNeeded)
                compare(scrollbar.visible,count>8)
                if(count>0) {
                    keyClick(Qt.Key_End);keyClick(Qt.Key_Return)
                    compare(dropdown.currentIndex,count-1)
                }
                dropdown.popup.close();tryCompare(dropdown.popup,"visible",false)
            }
        }
        function test_09_signal_monitor() {
            const toggle = findChild(overview, "signalMonitorToggle")
            verify(!toggle.expanded && !stub.monitoring)
            verify(!findChild(overview, "axisWaveformChart"))
            toggle.clicked()
            tryCompare(stub, "monitoring", true)
            const chart = findChild(overview, "axisWaveformChart")
            verify(chart !== null)
            overview.contentItem.contentY = overview.contentHeight - overview.availableHeight
            const plot = findChild(chart, "signalPlot")
            tryVerify(() => plot.available && plot.width > 0 && plot.height > 0 && chart.height > plot.height)
            tryVerify(() => chart.count > 2)
            compare(findChild(chart, "monitorCommand").text, "Output disabled")
            stub.armed = true
            compare(findChild(chart, "monitorCommand").text, "L05000I020")
            stub.armed = false
            const freeze = findChild(chart, "monitorFreeze")
            freeze.clicked()
            const count = chart.count
            findChild(chart, "monitorAxis5").clicked()
            compare(chart.axis, 5)
            wait(80);compare(chart.count, count)
            findChild(chart, "monitorClear").clicked()
            compare(chart.count, 0)
            palette.dark = false;surface.width = 460
            freeze.clicked()
            tryVerify(() => chart.count > 1)
            verify(chart.width <= overview.availableWidth)
            pages.currentIndex = 1
            tryCompare(stub, "monitoring", false)
            pages.currentIndex = 0
            tryCompare(stub, "monitoring", true)
            toggle.clicked()
            tryCompare(stub, "monitoring", false)
            tryVerify(() => !findChild(overview, "axisWaveformChart"))
        }
    }
}
