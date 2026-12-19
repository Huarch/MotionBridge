import QtQuick
import QtQuick.Controls
import QtQuick3D
import MotionBridge.Native

Rectangle {
    id: root

    required property real l0
    required property real l1
    required property real l2
    required property real r0
    required property real r1
    required property real r2
    property bool darkTheme: true
    property bool solidSurface: false
    property bool showGrid: true
    property string currentView: "perspective"
    readonly property bool softwareRenderer: GraphicsInfo.api===GraphicsInfo.Software
    // The device's visual front is the osr-emu front, not the cylinder axis.
    // This is a front view turned about 30 degrees into a readable oblique.
    // osr-emu uses a Z-up orbit camera. Keep the same convention here so the
    // device remains upright and the default composition matches its viewer.
    property real orbitYaw: 54
    property real orbitPitch: 24
    property real cameraDistance: 560
    readonly property vector3d cameraTarget: Qt.vector3d(0, 125, 35)
    property vector3d orbitTarget: cameraTarget
    readonly property real orbitYawRadians: orbitYaw * Math.PI / 180
    readonly property real orbitPitchRadians: orbitPitch * Math.PI / 180

    // Display the final six-axis pose in the model's Z-up frame: stroke Z,
    // surge -Y, sway X. Keep the original neutral position and visual scales,
    // but do not invent surge motion from stroke/sway when L1 is unchanged.
    readonly property real l0Centered: l0 - 0.5
    readonly property real l1Centered: l1 - 0.5
    readonly property real l2Centered: l2 - 0.5
    readonly property real carriageX: l2Centered * 59.66
    readonly property real carriageY: 212.398 - l1Centered * 41.883
    readonly property real carriageZ: -14.996 + l0Centered * 78.045
    readonly property color backgroundColor: solidSurface ? (darkTheme ? "#2B2B2B" : "#FFFFFF") : (darkTheme ? "#0AFFFFFF" : "#80FFFFFF")
    readonly property color frameColor: darkTheme ? "#14FFFFFF" : "#14000000"
    readonly property color mutedColor: darkTheme ? "#A4A4A4" : "#747474"
    // Neutral value hierarchy carries the form. Reserve chroma for the small
    // joints, rather than coloring a large housing with the UI's bright accent.
    // Physical materials stay identical in both themes; the stage adapts.
    QtObject {
        id: palette
        readonly property color base: "#292E34"
        readonly property color shell: "#575C63"
        readonly property color receiver: "#454C53"
        readonly property color caseBody: "#72777D"
        readonly property color steel: "#8B9299"
        readonly property color joint: "#3C717E"
        readonly property color grid: root.darkTheme ? "#41464D" : "#D5DADF"
    }

    // All link ends use the receiver's current transform, including roll and
    // pitch, rather than a second independently computed/animated position.
    function attachmentPoint(x, y, z) {
        return carriage.sceneTransform.times(Qt.vector3d(x, y, z))
    }

    function resetCamera() {
        orbitTarget = cameraTarget
        orbitYaw = 54
        orbitPitch = 24
        cameraDistance = 560
        currentView = "perspective"
    }

    function zoom(factor) { cameraDistance = Math.max(240,Math.min(1000,cameraDistance*factor)) }

    function setAxisView(yaw, pitch) {
        currentView = pitch>80 ? "top" : yaw===0 ? "side" : "front"
        orbitYaw = yaw
        orbitPitch = pitch
        orbitTarget = cameraTarget
        cameraDistance = 560
    }

    function lookAtQuaternion(position, target) {
        let fx = target.x - position.x
        let fy = target.y - position.y
        let fz = target.z - position.z
        const fl = Math.sqrt(fx * fx + fy * fy + fz * fz)
        if (fl < 0.00001)
            return Qt.quaternion(1, 0, 0, 0)
        fx /= fl; fy /= fl; fz /= fl

        // right = normalize(forward × worldUp), worldUp = (0, 0, 1)
        let rx = fy
        let ry = -fx
        let rz = 0
        let rl = Math.sqrt(rx * rx + ry * ry)
        if (rl < 0.00001) {
            rx = 1; ry = 0; rz = 0; rl = 1
        }
        rx /= rl; ry /= rl; rz /= rl

        // up = right × forward
        const ux = ry * fz - rz * fy
        const uy = rz * fx - rx * fz
        const uz = rx * fy - ry * fx

        // Rotation matrix columns are local right, local up and local +Z.
        const m00 = rx,  m01 = ux,  m02 = -fx
        const m10 = ry,  m11 = uy,  m12 = -fy
        const m20 = rz,  m21 = uz,  m22 = -fz
        const trace = m00 + m11 + m22
        let qw, qx, qy, qz, s
        if (trace > 0) {
            s = Math.sqrt(trace + 1) * 2
            qw = 0.25 * s
            qx = (m21 - m12) / s
            qy = (m02 - m20) / s
            qz = (m10 - m01) / s
        } else if (m00 > m11 && m00 > m22) {
            s = Math.sqrt(1 + m00 - m11 - m22) * 2
            qw = (m21 - m12) / s
            qx = 0.25 * s
            qy = (m01 + m10) / s
            qz = (m02 + m20) / s
        } else if (m11 > m22) {
            s = Math.sqrt(1 + m11 - m00 - m22) * 2
            qw = (m02 - m20) / s
            qx = (m01 + m10) / s
            qy = 0.25 * s
            qz = (m12 + m21) / s
        } else {
            s = Math.sqrt(1 + m22 - m00 - m11) * 2
            qw = (m10 - m01) / s
            qx = (m02 + m20) / s
            qy = (m12 + m21) / s
            qz = 0.25 * s
        }
        const ql = Math.sqrt(qw * qw + qx * qx + qy * qy + qz * qz)
        return Qt.quaternion(qw / ql, qx / ql, qy / ql, qz / ql)
    }

    color: backgroundColor
    radius: 8
    border.color: frameColor
    clip: true

    View3D {
        id: viewport
        visible: !root.softwareRenderer
        anchors.fill: parent
        anchors.margins: 1
        renderMode: View3D.Offscreen
        camera: camera

        environment: SceneEnvironment {
            backgroundMode: SceneEnvironment.Transparent
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.Medium
            tonemapMode: SceneEnvironment.TonemapModeAces
        }

        Node {
            DirectionalLight {
                eulerRotation: Qt.vector3d(-38, 45, 0)
                brightness: .95
                color: "#FFFFFF"
                ambientColor: root.darkTheme ? "#404040" : "#494949"
                castsShadow: true
                shadowFactor: 12
                shadowMapQuality: Light.ShadowMapQualityMedium
            }

            DirectionalLight {
                eulerRotation: Qt.vector3d(24, -132, 0)
                brightness: .45
                color: "#F4F4F4"
                ambientColor: "#000000"
                castsShadow: false
            }

            DirectionalLight {
                eulerRotation: Qt.vector3d(-52, 154, 0)
                brightness: .3
                color: "#E8E8E8"
                ambientColor: "#000000"
                castsShadow: false
            }

            PerspectiveCamera {
                id: camera
                position: Qt.vector3d(
                              root.orbitTarget.x
                                  + root.cameraDistance * Math.cos(root.orbitPitchRadians)
                                    * Math.cos(root.orbitYawRadians),
                              root.orbitTarget.y
                                  + root.cameraDistance * Math.cos(root.orbitPitchRadians)
                                    * Math.sin(root.orbitYawRadians),
                              root.orbitTarget.z
                                  + root.cameraDistance * Math.sin(root.orbitPitchRadians))
                rotation: root.lookAtQuaternion(position, root.orbitTarget)
                clipNear: 5
                clipFar: 2500
                fieldOfView: 44

                DirectionalLight {
                    brightness: .35
                    color: "#F0F0F0"
                    ambientColor: "#000000"
                    castsShadow: false
                }
            }

            Node {
                visible: root.showGrid
                Repeater3D {
                    model: 9
                    Model {
                        required property int index
                        source: "#Cube"
                        position: Qt.vector3d(index*40-160,120,-105)
                        scale: Qt.vector3d(.004,3.2,.004)
                        materials: PrincipledMaterial { baseColor: palette.grid; lighting: PrincipledMaterial.NoLighting }
                    }
                }
                Repeater3D {
                    model: 9
                    Model {
                        required property int index
                        source: "#Cube"
                        position: Qt.vector3d(0,index*40-40,-105)
                        scale: Qt.vector3d(3.2,.004,.004)
                        materials: PrincipledMaterial { baseColor: palette.grid; lighting: PrincipledMaterial.NoLighting }
                    }
                }
            }

            // The shell and arm geometry comes from the same MIT-licensed
            // osr-emu SR6 model used by F8Studio, rendered natively by Qt.
            Node {
                eulerRotation.x: -90

                ObjGeometry { id: baseGeometry; source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/base.obj" }
                ObjGeometry { id: lidGeometry; source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/lid.obj" }
                ObjGeometry { id: servoGeometry; source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/main-arm-servos.obj" }
                ObjGeometry { id: armGeometry; source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/arm.obj" }
                ObjGeometry { id: leftPitcherGeometry; source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/left-pitcher.obj" }
                ObjGeometry { id: rightPitcherGeometry; source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/right-pitcher.obj" }

                PrincipledMaterial {
                    id: shellMaterial
                    baseColor: palette.shell
                    metalness: 0.12
                    roughness: 0.7
                }
                PrincipledMaterial {
                    id: darkMetalMaterial
                    baseColor: palette.base
                    metalness: 0.2
                    roughness: 0.65
                }

                Model { geometry: baseGeometry; materials: darkMetalMaterial; castsShadows: true; receivesShadows: true }
                Model { geometry: lidGeometry; materials: shellMaterial; castsShadows: true; receivesShadows: true }
                Model { geometry: servoGeometry; materials: darkMetalMaterial; castsShadows: true }

                Model {
                    geometry: armGeometry
                    position: Qt.vector3d(58.5, 0, 49.92)
                    eulerRotation.y: 180
                    materials: shellMaterial
                    castsShadows: true
                }
                Model {
                    geometry: armGeometry
                    position: Qt.vector3d(-58.5, 0, 49.92)
                    materials: shellMaterial
                    castsShadows: true
                }
                Model {
                    geometry: armGeometry
                    position: Qt.vector3d(58.5, 30, 49.92)
                    eulerRotation: Qt.vector3d(180, 180, 0)
                    materials: shellMaterial
                    castsShadows: true
                }
                Model {
                    geometry: armGeometry
                    position: Qt.vector3d(-58.5, 30, 49.92)
                    eulerRotation.x: 180
                    materials: shellMaterial
                    castsShadows: true
                }
                Model {
                    geometry: leftPitcherGeometry
                    position: Qt.vector3d(14.318, -29.72, 49.325)
                    eulerRotation.x: -10.845
                    materials: shellMaterial
                    castsShadows: true
                }
                Model {
                    geometry: rightPitcherGeometry
                    position: Qt.vector3d(-14.318, -29.72, 49.325)
                    eulerRotation.x: -10.845
                    materials: shellMaterial
                    castsShadows: true
                }
            }

            LinkRod {
                startPoint: Qt.vector3d(-73, 49.92, 50)
                objectName: "previewLink0"
                endPoint: root.attachmentPoint(-78.75, 0, 0)
                rodColor: palette.steel
                bearingColor: palette.joint
                flat: true
            }
            LinkRod {
                startPoint: Qt.vector3d(-73, 49.92, -80)
                objectName: "previewLink1"
                endPoint: root.attachmentPoint(-72.75, 0, 0)
                rodColor: palette.steel
                bearingColor: palette.joint
                flat: true
            }
            LinkRod {
                startPoint: Qt.vector3d(73, 49.92, 50)
                objectName: "previewLink2"
                endPoint: root.attachmentPoint(78.75, 0, 0)
                rodColor: palette.steel
                bearingColor: palette.joint
                flat: true
            }
            LinkRod {
                startPoint: Qt.vector3d(73, 49.92, -80)
                objectName: "previewLink3"
                endPoint: root.attachmentPoint(72.75, 0, 0)
                rodColor: palette.steel
                bearingColor: palette.joint
                flat: true
            }
            LinkRod {
                startPoint: Qt.vector3d(-14.318, 63.44, 103.38)
                objectName: "previewLink4"
                endPoint: root.attachmentPoint(-72.75, 14.016, 53.18)
                rodColor: palette.steel
                bearingColor: palette.joint
                flat: true
                linkWidth: 7
                linkThickness: 4
            }
            LinkRod {
                startPoint: Qt.vector3d(14.318, 63.44, 103.38)
                objectName: "previewLink5"
                endPoint: root.attachmentPoint(72.75, 14.016, 53.18)
                rodColor: palette.steel
                bearingColor: palette.joint
                flat: true
                linkWidth: 7
                linkThickness: 4
            }

            Node {
                id: carriage
                objectName: "previewCarriage"
                position: Qt.vector3d(root.carriageX, root.carriageY, root.carriageZ)
                // Z is stroke/twist, X is lateral, Y is fore/aft.
                // Roll tilts about Y; rotating about Z would add another yaw.
                eulerRotation: Qt.vector3d((root.r2 - 0.5) * 50,
                                           (0.5 - root.r1) * 30.24,
                                           0)

                ObjGeometry {
                    id: receiverGeometry
                    source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/receiver.obj"
                }

                Model {
                    geometry: receiverGeometry
                    eulerRotation.x: -90
                    castsShadows: true
                    receivesShadows: true
                    materials: PrincipledMaterial {
                        baseColor: palette.receiver
                        metalness: 0.18
                        roughness: 0.62
                    }
                }

                ObjGeometry {
                    id: caseGeometry
                    source: "qrc:/qt/qml/MotionBridge/App/assets/models/sr6/case.obj"
                }

                Node {
                    objectName: "previewTwist"
                    eulerRotation.z: (root.r0 - 0.5) * 240
                    Model {
                        geometry: caseGeometry
                        eulerRotation.x: -90
                        castsShadows: true
                        receivesShadows: true
                        materials: PrincipledMaterial {
                            baseColor: palette.caseBody
                            metalness: 0.18
                            roughness: 0.65
                        }
                    }
                }

            }
        }

    }

    // Keep input handling outside View3D. 2D pointer handlers embedded in a
    // View3D do not consistently own the complete preview surface on Windows.
    MouseArea {
        id: orbitInput
        z: 2
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
        hoverEnabled: true
        preventStealing: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        property point previousPosition: Qt.point(0, 0)

        onPressed: mouse => {
            previousPosition = Qt.point(mouse.x, mouse.y)
            forceActiveFocus()
        }

        onPositionChanged: mouse => {
            if (mouse.buttons === Qt.NoButton)
                return

            const dx = mouse.x - previousPosition.x
            const dy = mouse.y - previousPosition.y
            previousPosition = Qt.point(mouse.x, mouse.y)

            const middlePans = (mouse.buttons & Qt.MiddleButton)
                               && (mouse.modifiers & Qt.ShiftModifier)
            const orbits = (mouse.buttons & Qt.LeftButton)
                           || ((mouse.buttons & Qt.MiddleButton) && !middlePans)
            const pans = (mouse.buttons & Qt.RightButton) || middlePans

            if (orbits) {
                root.currentView = "custom"
                root.orbitYaw += dx * 0.35
                root.orbitPitch = Math.max(-89,
                                           Math.min(89,
                                                    root.orbitPitch + dy * 0.35))

                if (Math.abs(root.orbitYaw) > 3600)
                    root.orbitYaw %= 360
            } else if (pans) {
                const factor = root.cameraDistance / Math.max(1, height)
                const right = camera.right
                const up = camera.up
                root.orbitTarget = root.orbitTarget
                    .minus(Qt.vector3d(right.x * dx * factor,
                                      right.y * dx * factor,
                                      right.z * dx * factor))
                    .plus(Qt.vector3d(up.x * dy * factor,
                                     up.y * dy * factor,
                                     up.z * dy * factor))
            }
        }

        onWheel: wheel => {
            const zoomFactor = Math.exp(-wheel.angleDelta.y * 0.001)
            root.cameraDistance = Math.max(240,
                                           Math.min(1000,
                                                    root.cameraDistance * zoomFactor))
            wheel.accepted = true
        }

        onDoubleClicked: mouse => {
            if (mouse.button === Qt.LeftButton)
                root.resetCamera()
        }
    }

    Canvas {
        id: triad
        z: 3
        width: 72; height: 72
        anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 12
        property vector3d viewRight: camera.right
        property vector3d viewUp: camera.up
        onViewRightChanged: requestPaint()
        onViewUpChanged: requestPaint()
        onPaint: {
            const c=getContext("2d");c.reset();c.lineCap="round";c.font='11px "Segoe UI"';c.textAlign="center";c.textBaseline="middle"
            const axes=[{x:1,y:0,z:0,label:"X",color:"#E88989"},{x:0,y:1,z:0,label:"Y",color:"#7EC99F"},{x:0,y:0,z:1,label:"Z",color:"#7CB8F1"}]
            for(const a of axes){
                const x=36+(a.x*viewRight.x+a.y*viewRight.y+a.z*viewRight.z)*23
                const y=36-(a.x*viewUp.x+a.y*viewUp.y+a.z*viewUp.z)*23
                c.strokeStyle=a.color;c.lineWidth=1.5;c.beginPath();c.moveTo(36,36);c.lineTo(x,y);c.stroke()
                c.fillStyle=a.color;c.beginPath();c.arc(x,y,8,0,Math.PI*2);c.fill();c.fillStyle="#17202B";c.fillText(a.label,x,y)
            }
        }
    }
    Text {
        anchors.centerIn: parent
        visible: root.softwareRenderer
        width: parent.width-48
        text: qsTr("3D rendering is unavailable with software display mode.")
        color: root.mutedColor; font.pixelSize: 13
        wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
    }
}
