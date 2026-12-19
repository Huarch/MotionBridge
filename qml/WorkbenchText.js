.pragma library

function axisLabels() { return [qsTr("Stroke"), qsTr("Surge"), qsTr("Sway"), qsTr("Twist"), qsTr("Roll"), qsTr("Pitch")] }
function motionLabel(state) {
    switch (state) {
    case "active": case "holding": return qsTr("Active")
    case "returning": case "releasing": return qsTr("Releasing")
    case "acquiring": return qsTr("Acquiring")
    case "unmapped": return qsTr("Unmapped")
    case "fault": return qsTr("Fault")
    default: return qsTr("Idle")
    }
}
function partLabel(part) {
    const keys = ["vaginal_origin","anal_origin","mouth_origin","right_hand","left_hand","right_foot","left_foot","right_breast_contact","left_breast_contact","body_motion","both_feet","both_hands","both_breasts"]
    const labels = [qsTr("Vaginal"),qsTr("Anal"),qsTr("Mouth"),qsTr("Right hand"),qsTr("Left hand"),qsTr("Right foot"),qsTr("Left foot"),qsTr("Right breast"),qsTr("Left breast"),qsTr("Body motion"),qsTr("Both feet"),qsTr("Both hands"),qsTr("Both breasts")]
    const index = keys.indexOf(part)
    return index < 0 ? "" : labels[index]
}
function modeLabel(mode) {
    if (mode === "STANDARD" || mode === "standard") return qsTr("Standard")
    if (mode === "DRIVEN" || mode === "driven") return qsTr("Driven")
    if (mode === "auto") return qsTr("Auto")
    if (mode === "LEGACY") return qsTr("Action-mapped stream")
    return qsTr("Waiting for data")
}
function reasonLabel(reason) {
    if (reason && (reason.indexOf("scene_") >= 0 || reason.indexOf("performer_") >= 0 || reason.indexOf("client_room_") >= 0 || reason.indexOf("room_") === 0)) return qsTr("Waiting for local participants")
    switch (reason) {
    case "action_mapped_stream": return qsTr("Action-mapped stream")
    case "incomplete_contacts": case "geometry_unavailable": case "candidate_limit": return qsTr("Contact data incomplete")
    case "outside_distance": case "virtual_outside_distance": return qsTr("Outside distance limit")
    case "virtual_reference_unavailable": case "virtual_pose_incomplete": return qsTr("Body pose unavailable")
    case "virtual_target_missing": return qsTr("Selected body unavailable")
    case "waiting_for_contact": return qsTr("Waiting for contact")
    case "contact": return qsTr("Contact detected")
    default: return qsTr("Waiting for data")
    }
}
