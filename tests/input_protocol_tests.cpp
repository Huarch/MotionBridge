#include "fallen_doll_input.hpp"
#include "motion_bridge/motion_engine.hpp"
#include "motion_bridge/contact_router.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QTemporaryDir>
#include <QThread>

#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace motion_bridge;

namespace {
int checks = 0;
void require(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}

QByteArray encode(const QJsonObject& object) {
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

QList<QByteArray> lines(const QString& path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Cannot open protocol fixture");
    QList<QByteArray> result;
    for (const auto& line : file.readAll().split('\n')) if (!line.trimmed().isEmpty()) result.push_back(line);
    return result;
}

class Reader {
public:
    QTemporaryDir directory;
    FallenDollInput input;
    std::vector<MotionFrame> frames;
    QString detail;
    QString path;

    Reader() {
        require(directory.isValid(), "Cannot create input test directory");
        path = QDir(directory.path()).filePath("motion.ndjson");
        QFile file(path);
        require(file.open(QIODevice::WriteOnly), "Cannot create spool");
        file.close();
        QObject::connect(&input, &FallenDollInput::frame_ready, &input,
            [this](MotionFrame frame) { frames.push_back(std::move(frame)); });
        QObject::connect(&input, &FallenDollInput::connection_changed, &input,
            [this](bool, const QString& value) { detail = value; });
        input.set_spool_path(path);
        input.start();
    }

    void append(const QByteArray& bytes) {
        QFile file(path);
        require(file.open(QIODevice::WriteOnly | QIODevice::Append), "Cannot append spool");
        require(file.write(bytes) == bytes.size(), "Short spool write");
        file.close();
        require(QMetaObject::invokeMethod(&input, "read_appended", Qt::DirectConnection), "Cannot trigger reader");
    }
    void packet(const QJsonObject& object) { append(encode(object)); }
    void settle() {
        QThread::msleep(3);
        QCoreApplication::processEvents();
    }
};

void check_active(const MotionFrame& frame, const double expected_l0 = 0.6) {
    MotionEngine engine;
    const auto result = engine.process(frame);
    require(result.state == MotionState::Active, "Fixture must produce active motion");
    require(std::abs(result.raw_axes[0] - expected_l0) < 1e-6, "Calibrated L0 differs from fixture geometry");
}

void virtual_pose_protocol_tests(const QString& root) {
    auto packet=QJsonDocument::fromJson(lines(root+"/adapters/motion-frame-v1.all-contacts.example.ndjson").front()).object();
    auto participants=packet["participants"].toArray();
    auto actor=participants.last().toObject();
    const auto bones=actor["bones"].toArray();
    require(bones.size()>=2,"Virtual input fixture needs two real poses");
    const QJsonObject pose{{"rootBone",bones[0].toObject()["name"]},{"targetBone",bones[1].toObject()["name"]},
        {"upAxis","+local_y"},{"rightAxis","-local_x"}};
    actor["drivenPose"]=pose;packet["participants"]=QJsonArray{actor};
    Reader reader;reader.packet(packet);
    require(reader.frames.size()==1&&reader.frames[0].participants[0].driven_pose.has_value(),"Public input lost independent body pose");
    ContactRouter router;auto cfg=router.config();cfg.mode=ContactDriveMode::Driven;router.configure(cfg);
    const auto routed=router.route(reader.frames[0],{});
    require(routed&&routed->driven_axes&&routed->participants.size()==1,"One parsed character still requires a real reference pair");
    actor["drivenPose"]=QJsonObject{{"rootBone","root"},{"targetBone","body"},{"upAxis","+local_y"},{"rightAxis","-local_y"}};
    packet["participants"]=QJsonArray{actor};Reader invalid;invalid.packet(packet);
    require(invalid.frames.empty(),"Parallel virtual axes must be rejected");

    // The same optional declaration must survive the native participant/end path.
    auto records=lines(root+"/tests/fixtures/all-contacts/fallen-doll-demo.ndjson");
    Reader native;bool declared=false;
    for(const auto& line:records) {
        auto record=QJsonDocument::fromJson(line).object();
        if(record["type"].toString()==u"skeleton_binary"&&!declared) {
            const auto native_bones=record["bones"].toArray();auto trailer=record["trailer"].toObject();
            trailer["drivenPose"]=QJsonObject{{"rootBone",native_bones[0].toObject()["name"]},
                {"targetBone",native_bones[1].toObject()["name"]},{"upAxis","+local_y"},{"rightAxis","-local_x"}};
            record["trailer"]=trailer;declared=true;
        }
        native.packet(record);
    }
    bool parsed=false;
    for(const auto& frame:native.frames) for(const auto& p:frame.participants) parsed|=p.driven_pose.has_value();
    require(parsed,"Native framing dropped Driven pose metadata");
}

void activity_window_tests(const QString& root) {
    auto packet = QJsonDocument::fromJson(lines(root + "/adapters/motion-frame-v1.extended.example.ndjson").front()).object();
    auto geometry = packet["directGeometry"].toObject();
    geometry.remove("l0MinMeters"); geometry.remove("l0MaxMeters");
    geometry["l0Normalization"] = "activity_window";
    packet["directGeometry"] = geometry;
    Reader reader; reader.packet(packet);
    require(reader.frames.size() == 1 && reader.frames[0].l0_activity_window
            && !reader.frames[0].l0_reference_length, "Activity window must remain distinct from reference length");
    MotionEngine engine;
    const auto first = engine.process(reader.frames[0]);
    require(first.state == MotionState::Active && std::abs(first.raw_axes[0] - .5) < 1e-6,
            "Uncalibrated activity window must initialize around the observed offset");
    // Existing native fixtures declare both an activity mode and calibration.
    // Parsing must preserve the mode while the explicit range takes priority.
    Reader native;
    const auto records = lines(root + "/tests/fixtures/motion-protocol/fallen-doll-playtest.ndjson");
    for (int i = 0; i < 3; ++i) native.append(records[i] + '\n');
    require(native.frames.size() == 1 && native.frames[0].l0_activity_window,
            "Native stream dropped the activity normalization contract");
    check_active(native.frames[0], .5);
}

void vaginal_contact_tests(const QString& root) {
    auto active = QJsonDocument::fromJson(lines(root + "/adapters/motion-frame-v1.extended.example.ndjson").front()).object();
    auto participants = active["participants"].toArray();
    auto actor = participants[2].toObject();
    auto surfaces = actor["targetFrames"].toArray();
    auto surface = surfaces[0].toObject();
    surface["contactSemantic"] = "vaginal_origin";
    surfaces[0] = surface; actor["targetFrames"] = surfaces;
    auto bones = actor["bones"].toArray();
    auto forward = bones[1].toObject();
    forward["pos"] = QJsonArray{0, .14, .1};
    bones[1] = forward; actor["bones"] = bones;
    participants[2] = actor; active["participants"] = participants;
    Reader reader; reader.packet(active);
    require(reader.frames.size() == 1, "Explicit vaginal contact frame must parse");
    const auto& frame = reader.frames.front();
    require(frame.target_frame && frame.target_frame->contact_semantic == "vaginal_origin",
            "Selected native target must retain its vaginal contact semantic");
    MotionEngine engine; const auto result = engine.process(frame);
    require(result.contact.target_mode == "vaginal_contact_frame", "Vaginal semantic must reach the geometry model");
    require(result.contact.rotation_valid && std::abs(result.contact.pitch_degrees) > 5,
            "Tilted entrance must have geometric pitch on its first frame");
    require(std::abs(result.raw_axes[0] - .6) < 1e-6, "Explicit L0 calibration must survive the new model");

    surface["contactSemantic"] = false;
    surfaces[0] = surface; actor["targetFrames"] = surfaces;
    participants[2] = actor; active["participants"] = participants;
    Reader malformed; malformed.packet(active);
    require(malformed.frames.empty(), "A malformed contact semantic must reject a public frame");

    surface["contactSemantic"] = "future-contact-model";
    surfaces[0] = surface; actor["targetFrames"] = surfaces;
    participants[2] = actor; active["participants"] = participants;
    Reader future; future.packet(active);
    require(future.frames.size() == 1, "Unknown optional contact semantic must be accepted");
    MotionEngine generic;
    require(generic.process(future.frames.front()).contact.target_mode != "vaginal_contact_frame",
            "Unknown optional contact semantic must not activate vaginal geometry");

    for (const auto* fixture : {"demo.ndjson", "playtest-ada.ndjson", "playtest-alet.ndjson"}) {
        const auto wire = lines(root + "/tests/fixtures/vaginal-contact/" + fixture);
        Reader native;
        for (const auto& record : wire) native.append(record + '\n');
        require(native.frames.size() == 1 && native.frames[0].target_frame,
                "Actual edition serializer output must retain its native target frame");
        require(native.frames[0].target_frame->contact_semantic == "vaginal_origin",
                "Actual Mod contact semantic was lost in framed input");
        MotionEngine native_engine;
        const auto geometry = native_engine.process(native.frames[0]);
        require(geometry.state == MotionState::Active && geometry.contact.target_mode == "vaginal_contact_frame",
                "Native Mod fixture must activate vaginal geometry");
        require(std::abs(geometry.raw_axes[0] - .5) < 1e-6,
                "Native Mod fixture must use live length without a software normalization toggle");
        require(native.frames[0].target_frame->source_bone ==
                (QString::fromLatin1(fixture)=="playtest-ada.ndjson" ? "gen" : "M_Gen"),
                "Demo and ADA native target names must remain separate");
        if(QString::fromLatin1(fixture)!="playtest-ada.ndjson")
            require(native.frames[0].target_frame->orientation_bone=="M_Gen"
                &&native.frames[0].target_frame->orientation_up_axis=="+local_y"
                &&native.frames[0].target_frame->orientation_right_axis=="-local_x"
                &&native.frames[0].target_frame->origin_mode=="lateral_midpoint"
                &&native.frames[0].target_frame->left_bone=="L_Labia_Minora3"
                &&native.frames[0].target_frame->right_bone=="R_Labia_Minora3",
                "Both edition serializers must preserve the physical entrance midpoint and rigid axes");
    }
}

void contact_model_tests(const QString& root) {
    struct ContactCase { const char* kind; const char* semantic; const char* mode; bool entrance; };
    const ContactCase cases[] = {
        {"mouth", "mouth_origin", "mouth_contact_frame", true},
        {"anal", "anal_origin", "anal_contact_frame", true},
        {"hand", "right_hand", "hand_contact_frame", false},
        {"foot", "right_foot", "foot_contact_frame", false},
        {"breast", "right_breast_contact", "breast_contact_frame", false}
    };
    for (const auto* edition : {"demo", "playtest"}) for (const auto& test : cases) {
        const auto wire = lines(root + "/tests/fixtures/contact-models/" + edition + '-' + test.kind + ".ndjson");
        require(wire.size() == 3, "Contact sample must have two participants and a terminator");
        Reader native;
        for (const auto& record : wire) native.append(record + '\n');
        require(native.frames.size() == 1 && native.frames[0].target_frame,
                "Actual contact serializer sample lost its selected target frame");
        const auto& frame = native.frames.front();
        const auto& surface = *frame.target_frame;
        require(surface.contact_semantic == test.semantic, "Native contact semantic was lost");
        if (QString::fromLatin1(test.kind) == "hand") {
            require(surface.orientation_bone == "R_Hand" && surface.orientation_up_axis == "+local_z"
                    && surface.orientation_right_axis == "-local_y", "Declared historic hand basis was lost");
            require(surface.l0_min_meters && surface.l0_max_meters
                    && std::abs(*surface.l0_min_meters - .08) < 1e-8
                    && std::abs(*surface.l0_max_meters - .27) < 1e-8, "Declared hand range was lost");
        }
        if (QString::fromLatin1(test.kind) == "mouth")
            require(surface.orientation_origin_bone == "M_Head", "Mouth rigid direction origin was lost");
        const auto target_packet = QJsonDocument::fromJson(wire[1]).object();
        if(QString::fromLatin1(test.kind)=="foot") {
            for(const bool invalid:{false,true}) {
                auto packet=target_packet;auto trailer=packet["trailer"].toObject();auto declarations=trailer["targetFrames"].toArray();
                for(int i=0;i<declarations.size();++i) {
                    auto declaration=declarations[i].toObject();declaration["mode"]="foot_surface";
                    if(invalid&&i==0)declaration["contactSemantic"]="right_hand";
                    declarations[i]=declaration;
                }
                trailer["targetFrames"]=declarations;packet["trailer"]=trailer;
                Reader area;area.append(wire[0]+'\n');area.packet(packet);area.append(wire[2]+'\n');
                require(invalid?area.frames.empty():area.frames.size()==1,"Foot surface parser must validate its foot semantic");
                if(!invalid)require(area.frames.front().target_frame&&area.frames.front().target_frame->mode=="foot_surface",
                    "Native foot area declaration was lost");
            }
        }
        if (QString::fromLatin1(test.kind) == "hand") {
            for(int bad=0;bad<6;++bad) {
                auto packet=target_packet;auto trailer=packet["trailer"].toObject();auto declarations=trailer["targetFrames"].toArray();
                for(int i=0;i<declarations.size();++i) {
                    auto d=declarations[i].toObject();d["mode"]="hand_surface";
                    d["contactSegments"]=QJsonArray{QJsonArray{d["sourceBone"],d["forwardBone"]}};
                    if(i==0) {
                        if(bad==1)d["contactSemantic"]="right_foot";
                        if(bad==2)d["contactSegments"]=QJsonArray{QJsonArray{d["sourceBone"]}};
                        if(bad==3)d["contactSegments"]=QJsonArray{QJsonArray{d["sourceBone"],d["sourceBone"]}};
                        if(bad==4)d["contactSegments"]="invalid";
                        if(bad==5)d["mode"]="plane_normal";
                    }
                    declarations[i]=d;
                }
                trailer["targetFrames"]=declarations;packet["trailer"]=trailer;
                Reader reader;reader.append(wire[0]+'\n');reader.packet(packet);reader.append(wire[2]+'\n');
                require(bad?reader.frames.empty():reader.frames.size()==1,"Finite hand declaration validation differs");
                if(!bad)require(reader.frames.front().target_frame&&reader.frames.front().target_frame->contact_segments.size()==1,
                    "Native finger segments were not preserved");
            }
        }
        if (QString::fromLatin1(edition) == "demo" && QString::fromLatin1(test.kind) == "hand") {
            for (const int bad_case : {0, 1, 2}) {
                auto malformed = target_packet;
                auto trailer = malformed["trailer"].toObject();
                auto declarations = trailer["targetFrames"].toArray();
                auto declaration = declarations[0].toObject();
                if (bad_case == 0) { declaration["l0MinMeters"] = .27; declaration["l0MaxMeters"] = .08; }
                if (bad_case == 1) declaration["orientationBone"] = false;
                declarations[0] = declaration;
                if (bad_case == 2) declarations.append(declaration);
                trailer["targetFrames"] = declarations; malformed["trailer"] = trailer;
                Reader rejected;
                rejected.append(wire[0] + '\n'); rejected.packet(malformed); rejected.append(wire[2] + '\n');
                require(rejected.frames.empty(), "Malformed native calibration must reject the complete sample");
                for (const auto& record : wire) {
                    auto recovered = QJsonDocument::fromJson(record).object();
                    recovered["frameSequence"] = 2;
                    rejected.packet(recovered);
                }
                require(rejected.frames.size() == 1 && rejected.frames.front().target_frame,
                        "A rejected declaration must not prevent the next valid sample");
            }
        }
        if (!test.entrance)
            require(target_packet["trailer"].toObject()["targetFrames"].toArray().size() == 2,
                    "Native surface contract must retain both side candidates");
        MotionEngine engine;
        const auto geometry = engine.process(frame);
        require(geometry.state == MotionState::Active && geometry.contact.target_mode == test.mode,
                "Native contact sample did not activate the declared geometry model");
        require(geometry.contact.rotation_valid, "Synthetic contact direction should be usable");
        require(std::abs(geometry.raw_axes[0] - (test.entrance ? .5 : 2.0 / 19.0)) < 1e-6,
                "Entrance and surface normalization policies disagree with their declarations");
        for (const auto axis : geometry.raw_axes.values) require(std::isfinite(axis), "Contact produced a nonfinite axis");

        // Carry the exact native declarations through the public parser too.
        QJsonArray participants, contacts;
        for (int index = 0; index < 2; ++index) {
            const auto packet = QJsonDocument::fromJson(wire[index]).object();
            const auto trailer = packet["trailer"].toObject();
            participants.append(QJsonObject{{"stableKey", packet["stableKey"]}, {"skeletonId", packet["modelName"]},
                {"role", trailer["role"]}, {"bones", packet["bones"]}, {"targetFrames", trailer["targetFrames"]}});
            for (const auto& contact : trailer["contactBones"].toArray()) contacts.append(contact);
        }
        const auto identity = target_packet["trailer"].toObject()["hanimeId"];
        Reader public_reader;
        public_reader.packet(QJsonObject{{"schema", "motion-frame/v1"}, {"gameId", "fallen-doll"},
            {"sequence", 1}, {"monotonicUs", 1000000}, {"participants", participants}, {"contactBones", contacts},
            {"action", QJsonObject{{"active", true}, {"id", identity}, {"category", "other"}}}});
        require(public_reader.frames.size() == 1, "Equivalent public contact declaration was rejected");
        MotionEngine public_engine;
        const auto public_geometry = public_engine.process(public_reader.frames.front());
        require(public_geometry.contact.target_mode == geometry.contact.target_mode
                && public_geometry.contact.rotation_valid, "Public and native contact models disagree");
        for (std::size_t axis = 0; axis < 6; ++axis)
            require(std::abs(public_geometry.raw_axes[axis] - geometry.raw_axes[axis]) < 1e-8,
                    "Public and native contact inputs must produce identical axes");
    }

    const auto example = QJsonDocument::fromJson(lines(root + "/adapters/motion-frame-v1.extended.example.ndjson").front()).object();
    const auto reject_surface = [&](const std::function<void(QJsonObject&)>& mutate) {
        auto malformed = example;
        auto participants = malformed["participants"].toArray();
        auto actor = participants[2].toObject();
        auto surfaces = actor["targetFrames"].toArray();
        auto surface = surfaces[0].toObject();
        mutate(surface);
        surfaces[0] = surface; actor["targetFrames"] = surfaces;
        participants[2] = actor; malformed["participants"] = participants;
        Reader rejected; rejected.packet(malformed);
        require(rejected.frames.empty(), "Malformed contact orientation/range must reject the public frame");
    };
    reject_surface([](auto& s) { s["orientationOriginBone"] = false; });
    reject_surface([](auto& s) { s["translationMode"] = false; });
    reject_surface([](auto& s) { s["contactInteriorBone"] = false; });
    reject_surface([](auto& s) { s["contactSemantic"]="right_hand"; s["contactInteriorBone"]="Inner"; });
    reject_surface([](auto& s) { s["secondaryOriginBone"] = QJsonArray{}; });
    reject_surface([](auto& s) { s["orientationBone"] = "Hand"; });
    reject_surface([](auto& s) { s["orientationUpAxis"] = "+local_z"; s["orientationRightAxis"] = "-local_y"; });
    reject_surface([](auto& s) { s["orientationBone"] = "Hand"; s["orientationUpAxis"] = "+local_w"; s["orientationRightAxis"] = "-local_y"; });
    reject_surface([](auto& s) { s["orientationBone"] = "Hand"; s["orientationUpAxis"] = "+local_z"; s["orientationRightAxis"] = "-local_z"; });
    reject_surface([](auto& s) { s["l0MinMeters"] = .08; });
    reject_surface([](auto& s) { s["l0MaxMeters"] = .27; });
    reject_surface([](auto& s) { s["l0MinMeters"] = .27; s["l0MaxMeters"] = .08; });
    reject_surface([](auto& s) { s["l0MinMeters"] = .08; s["l0MaxMeters"] = .08; });
    reject_surface([](auto& s) { s["l0MinMeters"] = ".08"; s["l0MaxMeters"] = .27; });
}

void public_tests(const QString& root) {
    const auto example = lines(root + "/adapters/motion-frame-v1.extended.example.ndjson");
    require(example.size() == 2, "Extended example must contain active/inactive records");
    const auto active = QJsonDocument::fromJson(example[0]).object();
    Reader reader;
    reader.append(example[0].left(example[0].size() / 2));
    require(reader.frames.empty(), "Partial JSON must not publish");
    reader.append(example[0].mid(example[0].size() / 2) + '\n');
    require(reader.frames.size() == 1, "Complete public frame must publish once");
    const auto& frame = reader.frames.front();
    require(frame.sequence == 0, "Sequence zero must be preserved");
    require(frame.target_participant_key == "target:1", "Explicit participant must defeat closer decoy");
    require(frame.target_frame.has_value(), "Public targetFrames must reach calculation");
    require(frame.active_axes[0] && !frame.active_axes[1] && !frame.active_axes[2] && frame.active_axes[5], "Public axis restrictions lost");
    check_active(frame);
    reader.append(example[1] + '\n');
    require(reader.frames.size() == 2 && !reader.frames.back().action_active, "Empty inactive frame must publish");

    auto decoy = active;
    auto participants = decoy["participants"].toArray();
    auto actor = participants[1].toObject();
    auto bones = actor["bones"].toArray();
    auto native_target = bones[0].toObject();
    native_target["name"] = "M_Gen";
    bones.append(native_target);
    actor["bones"] = bones;
    participants[1] = actor;
    decoy["participants"] = participants;
    Reader decoy_reader;
    decoy_reader.packet(decoy);
    require(decoy_reader.frames.size() == 1, "Decoy fixture rejected");
    check_active(decoy_reader.frames.front());

    auto extra_reference = active;
    auto with_reference = extra_reference["participants"].toArray();
    auto reference_decoy = with_reference[0].toObject();
    reference_decoy["stableKey"] = "reference:decoy";
    auto reference_bones = reference_decoy["bones"].toArray();
    for (int i = 0; i < reference_bones.size(); ++i) {
        auto bone = reference_bones[i].toObject();
        auto position = bone["pos"].toArray();
        position[1] = position[1].toDouble() + 2.0;
        bone["pos"] = position;
        reference_bones[i] = bone;
    }
    reference_decoy["bones"] = reference_bones;
    with_reference.prepend(reference_decoy);
    extra_reference["participants"] = with_reference;
    Reader reference_reader;
    reference_reader.packet(extra_reference);
    require(reference_reader.frames.size() == 1, "Explicit reference fixture rejected");
    check_active(reference_reader.frames.front());

    participants.removeAt(2);
    decoy["participants"] = participants;
    Reader absent_reader;
    absent_reader.packet(decoy);
    if (!absent_reader.frames.empty()) {
        MotionEngine engine;
        require(engine.process(absent_reader.frames.back()).state != MotionState::Active,
                "Missing explicit target must not fall back to native M_Gen on decoy");
    }

    for (const auto& reference : {
            QJsonObject{{"participantSlot", "missing-slot"}},
            QJsonObject{{"stableKey", "reference:1"}, {"participantSlot", "conflicting-slot"}}}) {
        auto missing_reference = active;
        auto pairs = missing_reference["contactPairs"].toArray();
        auto pair = pairs[0].toObject(); pair["reference"] = reference; pairs[0] = pair;
        missing_reference["contactPairs"] = pairs;
        Reader no_reference;
        no_reference.packet(missing_reference);
        if (!no_reference.frames.empty()) {
            MotionEngine engine;
            require(engine.process(no_reference.frames.back()).state != MotionState::Active,
                    "Unresolved or conflicting reference identity must not fall back to another actor");
        }
    }

    const auto reject = [&active](const std::function<void(QJsonObject&)>& change, const char* label) {
        auto packet = active;
        change(packet);
        Reader invalid;
        invalid.packet(packet);
        require(invalid.frames.empty(), label);
    };
    reject([](auto& p) { p.remove("sequence"); }, "Missing sequence accepted");
    reject([](auto& p) { p["sequence"] = -1; }, "Negative sequence accepted");
    reject([](auto& p) { p["sequence"] = 0.5; }, "Fractional sequence accepted");
    reject([](auto& p) { p["monotonicUs"] = -1; }, "Negative capture time accepted");
    reject([](auto& p) { p["action"] = QJsonObject{}; }, "Missing action.active accepted");
    reject([](auto& p) { p["requiredCapabilities"] = QJsonArray{"unknown/v99"}; }, "Unknown required capability accepted");
    reject([](auto& p) { p["requiredCapabilities"] = "contact-pairs/v1"; }, "Malformed capability declaration accepted");
    reject([](auto& p) { p["state"] = "inactive"; }, "Contradictory active/state accepted");
    reject([](auto& p) { p["state"] = "unknown"; }, "Unknown state accepted");
    reject([](auto& p) {
        auto pairs = p["contactPairs"].toArray(); auto pair = pairs[0].toObject();
        auto target = pair["target"].toObject(); target["stableKey"] = 17;
        pair["target"] = target; pairs[0] = pair; p["contactPairs"] = pairs;
    }, "Malformed target identity must not remove pairing constraint");
    reject([](auto& p) { auto a = p["participants"].toArray(); a.append(a[0]); p["participants"] = a; }, "Duplicate participant identity accepted");
    reject([](auto& p) { auto a = p["participants"].toArray(); auto x = a[0].toObject(); x["stableKey"] = ""; a[0] = x; p["participants"] = a; }, "Empty participant identity accepted");
    reject([](auto& p) { auto g = p["directGeometry"].toObject(); g["outputAxes"] = QJsonArray{"L3"}; p["directGeometry"] = g; }, "Unknown output axis accepted");
    reject([](auto& p) { auto g = p["directGeometry"].toObject(); g["l0MaxMeters"] = -1; p["directGeometry"] = g; }, "Reversed calibration accepted");
    reject([](auto& p) {
        auto a = p["participants"].toArray(); auto x = a[0].toObject(); auto b = x["bones"].toArray();
        auto y = b[0].toObject(); y["rot"] = QJsonArray{0, 0, 0, 0}; b[0] = y; x["bones"] = b; a[0] = x; p["participants"] = a;
    }, "Zero quaternion accepted");
    reject([](auto& p) {
        auto a = p["participants"].toArray(); auto x = a[0].toObject(); auto b = x["bones"].toArray();
        b.append(b[0]); x["bones"] = b; a[0] = x; p["participants"] = a;
    }, "Duplicate bone accepted");

    auto no_axes = active;
    auto geometry = no_axes["directGeometry"].toObject();
    geometry["outputAxes"] = QJsonArray{};
    no_axes["directGeometry"] = geometry;
    Reader disabled;
    disabled.packet(no_axes);
    require(disabled.frames.size() == 1, "Empty axes list is valid");
    for (const auto axis : disabled.frames[0].active_axes) require(!axis, "Explicit empty axes must disable all axes");

    Reader ordering;
    ordering.packet(active);
    ordering.packet(active);
    require(ordering.frames.size() == 1, "Duplicate session sequence replayed");
    auto next = active;
    next["sequence"] = 2;
    ordering.packet(next);
    next["sequence"] = 1;
    ordering.packet(next);
    require(ordering.frames.size() == 2, "Out-of-order session sequence replayed");
    next["sessionId"] = "second-session";
    next["sequence"] = 0;
    ordering.packet(next);
    require(ordering.frames.size() == 3, "New session must accept sequence reset");

    Reader overwritten;
    overwritten.packet(active);
    auto restarted = active;
    restarted["sessionId"] = "restarted-producer";
    restarted["padding"] = QString(4096, QLatin1Char('x'));
    QFile replacement(overwritten.path);
    require(replacement.open(QIODevice::WriteOnly | QIODevice::Truncate), "Cannot simulate producer restart");
    const auto replacement_bytes = encode(restarted);
    require(replacement.write(replacement_bytes) == replacement_bytes.size(), "Cannot write restarted producer frame");
    replacement.close();
    require(QMetaObject::invokeMethod(&overwritten.input, "read_appended", Qt::DirectConnection), "Cannot read restarted producer");
    require(overwritten.frames.size() == 2 && overwritten.frames.back().session_id == "restarted-producer",
            "Truncate and regrow past old offset must detect new session");

    Reader replaced;
    replaced.packet(active);
    const auto old_path = replaced.path + ".previous";
    require(QFile::rename(replaced.path, old_path), "Cannot move previous game stream aside");
    QFile new_game(replaced.path);
    require(new_game.open(QIODevice::WriteOnly), "Cannot create next game stream at the same path");
    require(new_game.write(replacement_bytes) == replacement_bytes.size(), "Cannot write next game session");
    new_game.close();
    require(QMetaObject::invokeMethod(&replaced.input, "read_appended", Qt::DirectConnection), "Cannot poll replacement stream");
    require(replaced.frames.size() == 2 && replaced.frames.back().session_id == "restarted-producer",
            "Replacing the shared stream must not leave the reader attached to the previous file");

    Reader bounded;
    bounded.append(QByteArray(4 * 1024 * 1024 + 1, 'x'));
    require(bounded.frames.empty(), "Oversized partial line published");
    bounded.append(encode(active));
    require(bounded.frames.empty(), "Tail of oversized record treated as new frame");
    bounded.packet(active);
    require(bounded.frames.size() == 1, "Reader failed to recover after oversized line");

    QFile oversized_replacement(overwritten.path);
    require(oversized_replacement.open(QIODevice::WriteOnly | QIODevice::Truncate), "Cannot truncate for oversized replacement");
    auto after_oversize = active;
    after_oversize["sessionId"] = "after-oversized-replacement";
    const QByteArray invalid_head = QByteArray(4 * 1024 * 1024 + 1, 'z') + '\n' + encode(after_oversize);
    require(oversized_replacement.write(invalid_head) == invalid_head.size(), "Cannot write oversized replacement");
    oversized_replacement.close();
    require(QMetaObject::invokeMethod(&overwritten.input, "read_appended", Qt::DirectConnection), "Cannot read oversized replacement");
    require(overwritten.frames.size() == 3, "Oversized first line after replacement blocked subsequent valid frame");
}

void framed_tests(const QString& fixture_directory) {
    for (const auto* edition : {"fallen-doll-demo", "fallen-doll-playtest", "fallen-doll-legacy049"}) {
        const auto records = lines(fixture_directory + '/' + edition + ".ndjson");
        require(records.size() >= 6, "Missing actual Lua lifecycle fixture");
        Reader reader;
        reader.append(records[0] + '\n');
        reader.settle();
        require(reader.frames.empty(), "Explicit partial frame must not use legacy coalescing timer");
        reader.append(records[1] + '\n');
        require(reader.frames.empty(), "Participant count alone must not publish without terminator");
        reader.append(records[2] + '\n');
        require(reader.frames.size() == 1 && reader.frames[0].participants.size() == 2, "Actual Lua complete sample must publish exactly once");
        check_active(reader.frames.front(), 0.5);
        if (QString::fromLatin1(edition) == "fallen-doll-demo") {
            Reader timed;
            for (int index = 0; index < 3; ++index) {
                auto packet = QJsonDocument::fromJson(records[index]).object();
                packet["captureMonotonicUs"] = 3456780;
                packet["captureClockKind"] = "ue_world_real_seconds";
                packet["nominalIntervalUs"] = 20000;
                timed.packet(packet);
            }
            require(timed.frames.size() == 1 && timed.frames.front().capture_monotonic_us == 3456780,
                    "Native source time must survive parsing without becoming arrival time");
            require(timed.frames.front().capture_clock_kind == "ue_world_real_seconds"
                    && timed.frames.front().nominal_interval_us == 20000, "Native clock domain/cadence was lost");
            Reader mismatched;
            for (int index = 0; index < 3; ++index) {
                auto packet = QJsonDocument::fromJson(records[index]).object();
                packet["captureMonotonicUs"] = index == 1 ? 3456781 : 3456780;
                packet["captureClockKind"] = "ue_world_real_seconds";
                packet["nominalIntervalUs"] = 20000;
                mismatched.packet(packet);
            }
            require(mismatched.frames.empty(), "Participants with different source timestamps must not form one frame");
        }
        QJsonArray equivalent_participants;
        QJsonArray equivalent_contacts;
        QJsonObject equivalent_geometry;
        for (int index = 0; index < 2; ++index) {
            const auto source = QJsonDocument::fromJson(records[index]).object();
            const auto trailer = source["trailer"].toObject();
            equivalent_participants.append(QJsonObject{
                {"stableKey", source["stableKey"]}, {"skeletonId", source["modelName"]},
                {"role", trailer["role"]}, {"participantSlot", trailer["participantSlot"]},
                {"participantTag", trailer["participantTag"]}, {"catalogId", trailer["catalogId"]},
                {"bones", source["bones"]}, {"targetFrames", trailer["targetFrames"]}});
            for (const auto& contact : trailer["contactBones"].toArray()) equivalent_contacts.append(contact);
            if (trailer["directGeometry"].isObject()) equivalent_geometry = trailer["directGeometry"].toObject();
        }
        const auto first_trailer = QJsonDocument::fromJson(records[0]).object()["trailer"].toObject();
        const QJsonObject equivalent{
            {"schema", "motion-frame/v1"}, {"gameId", "fallen-doll"}, {"sequence", 1}, {"monotonicUs", 1000000},
            {"action", QJsonObject{{"active", true}, {"id", first_trailer["hanimeId"]}, {"category", first_trailer["hanimeCategory"]}}},
            {"participants", equivalent_participants}, {"directGeometry", equivalent_geometry}, {"contactBones", equivalent_contacts}};
        Reader public_equivalent;
        public_equivalent.packet(equivalent);
        require(public_equivalent.frames.size() == 1, "Equivalent public geometry rejected");
        require(public_equivalent.frames[0].target_frame.has_value() && public_equivalent.frames[0].reference_plane.has_value(),
                "Public equivalent lost contact/reference planes");
        MotionEngine wire_engine, public_engine;
        const auto wire_result = wire_engine.process(reader.frames[0]);
        const auto public_result = public_engine.process(public_equivalent.frames[0]);
        require(public_result.state == wire_result.state, "Input paths disagree on motion validity");
        for (std::size_t axis = 0; axis < 6; ++axis)
            require(std::abs(public_result.raw_axes[axis] - wire_result.raw_axes[axis]) < 1e-8,
                    "Equivalent public and Lua geometry produced different axes");
        for (int index = 3; index < records.size(); ++index) reader.append(records[index] + '\n');
        require(reader.frames.size() == 4, "Lua lifecycle frames lost");
        require(reader.frames[1].state == "waiting" && reader.frames[2].state == "inactive"
                && reader.frames[3].state == "stopped", "Lua lifecycle state changed");
        reader.append(records[0] + '\n' + records[1] + '\n' + records[2] + '\n');
        require(reader.frames.size() == 4, "Old framed sequence replayed after lifecycle");

        Reader incomplete;
        incomplete.append(records[0] + '\n');
        incomplete.append(records[2] + '\n');
        require(incomplete.frames.empty(), "Incomplete sample accepted");
        incomplete.append(records[3] + '\n');
        require(incomplete.frames.size() == 1 && incomplete.frames[0].state == "waiting", "Lifecycle after partial sample must recover");

        Reader duplicate;
        duplicate.append(records[0] + '\n' + records[0] + '\n' + records[2] + '\n');
        require(duplicate.frames.empty(), "Duplicate participant/index passed frame count check");

        Reader bad_index;
        auto indexed = QJsonDocument::fromJson(records[1]).object();
        indexed["frameIndex"] = 9;
        bad_index.append(records[0] + '\n');
        bad_index.packet(indexed);
        bad_index.append(records[2] + '\n');
        require(bad_index.frames.empty(), "Out-of-range participant index accepted");

        Reader switch_source;
        switch_source.append(records[0] + '\n');
        const auto second_path = QDir(switch_source.directory.path()).filePath("second.ndjson");
        QFile second(second_path);
        require(second.open(QIODevice::WriteOnly), "Cannot create second source");
        second.close();
        switch_source.input.set_spool_path(second_path);
        switch_source.path = second_path;
        switch_source.append(records[1] + '\n' + records[2] + '\n');
        require(switch_source.frames.empty(), "Source switch merged participants from old source");

        Reader legacy;
        for (int index = 0; index < 2; ++index) {
            auto packet = QJsonDocument::fromJson(records[index]).object();
            for (const auto* key : {"sessionId", "frameSequence", "frameIndex", "frameParticipantCount", "sampleUnixMs", "clockKind"}) packet.remove(key);
            legacy.packet(packet);
        }
        legacy.settle();
        require(legacy.frames.size() == 1 && legacy.frames[0].participants.size() == 2, "Unframed legacy compatibility regressed");
        check_active(legacy.frames.front(), 0.5);
    }
}

void discovery_tests(const QString& root) {
    Reader reader;
    const auto public_frame = lines(root + "/adapters/motion-frame-v1.example.ndjson").front();
    const auto write = [](const QString& path, const QByteArray& content) {
        QFile file(path);
        require(file.open(QIODevice::WriteOnly), "Cannot create discovery candidate");
        require(file.write(content) == content.size(), "Cannot write discovery candidate");
        file.close();
    };
    write(reader.path, public_frame + '\n');
    const auto diagnostic_path = QDir(reader.directory.path()).filePath("precision.ndjson");
    write(diagnostic_path, "{\"type\":\"precision_capture\",\"value\":1}\n");
    QFile diagnostic(diagnostic_path);
    require(diagnostic.open(QIODevice::ReadWrite), "Cannot set diagnostic timestamp");
    require(diagnostic.setFileTime(QDateTime::currentDateTimeUtc().addMSecs(100), QFileDevice::FileModificationTime), "Cannot set diagnostic timestamp");
    diagnostic.close();
    reader.input.set_discovery_root(reader.directory.path());
    reader.input.set_auto_discovery(true);
    require(reader.input.spool_path() == QDir::cleanPath(reader.path), "Fresh diagnostics must not steal motion input");
}
void action_phase_tests(const QString& root) {
    auto packet=QJsonDocument::fromJson(lines(root+"/adapters/motion-frame-v1.example.ndjson").front()).object();
    auto action=packet["action"].toObject();action["phase"]="finish";packet["action"]=action;
    Reader reader;reader.packet(packet);
    require(reader.frames.size()==1&&reader.frames.back().action_phase=="finish","Public action stage must reach the engine");
    action["phase"]=7;packet["action"]=action;packet["sequence"]=2;reader.packet(packet);
    require(reader.frames.size()==1,"Malformed action stage must be rejected");
    auto native=lines(root+"/tests/fixtures/contact-models/demo-anal.ndjson");
    Reader native_reader;for(const auto& line:native)native_reader.append(line+'\n');
    require(native_reader.frames.size()==1&&native_reader.frames.back().action_phase=="normal","Native action stage must be retained");
    Reader mixed;for(int i=0;i<native.size();++i){
        auto record=QJsonDocument::fromJson(native[i]).object();
        if(i==1){auto trailer=record["trailer"].toObject();trailer["hanimePhase"]="finish";record["trailer"]=trailer;}
        mixed.packet(record);
    }
    require(mixed.frames.empty(),"One sampled frame must not combine participants from different action stages");
}
void mesh_tip_protocol_tests(const QString& root) {
    auto packet=QJsonDocument::fromJson(lines(root+"/adapters/motion-frame-v1.all-contacts.example.ndjson").front()).object();
    auto actors=packet["participants"].toArray();auto reference=actors[0].toObject(),target=actors[1].toObject();
    auto refs=reference["referenceFrames"].toArray();auto spec=refs[0].toObject();
    spec["referenceDirectionBone"]="tip";spec["outputAxes"]=QJsonArray{"L0"};
    auto bones=reference["bones"].toArray();auto tip=bones[2].toObject();tip["pos"]=QJsonArray{0,.08,0};bones[2]=tip;
    reference["bones"]=bones;refs[0]=spec;reference["referenceFrames"]=refs;actors[0]=reference;
    auto surfaces=target["bones"].toArray();for(auto value:surfaces){auto b=value.toObject();auto p=b["pos"].toArray();p[1]=p[1].toDouble()+.13;b["pos"]=p;value=b;}
    target["bones"]=surfaces;actors[1]=target;packet["participants"]=actors;
    Reader old;old.packet(packet);require(old.frames.size()==1,"Joint-only sample must parse");
    ContactRouter short_axis;require(!short_axis.route(old.frames[0],{}),"Old short joint segment must reproduce missing distal contact");
    spec["referenceTipOffsetMeters"]=QJsonArray{0,.185586348,0};
    spec["referenceTipPositionMeters"]=QJsonArray{0,.265586348,0};
    refs[0]=spec;reference["referenceFrames"]=refs;actors[0]=reference;packet["participants"]=actors;
    Reader corrected;corrected.packet(packet);require(corrected.frames.size()==1,"Mesh endpoint must survive protocol parsing");
    ContactRouter router;const auto selected=router.route(corrected.frames[0],{});
    require(selected&&router.status().contact,"Measured mesh endpoint must admit distal contact");
    MotionEngine engine;const auto output=engine.process(*selected);
    require(output.state==MotionState::Active&&std::abs(output.raw_axes[0]-.23/.265586348)<1e-6,"Mesh endpoint must determine physical L0 length");
    spec.remove("referenceTipPositionMeters");refs[0]=spec;reference["referenceFrames"]=refs;actors[0]=reference;packet["participants"]=actors;
    Reader missing;missing.packet(packet);require(missing.frames.empty(),"Missing live mesh endpoint must not silently use the joint");
}
void point_and_reference_protocol_tests(const QString& root) {
    const auto example=QJsonDocument::fromJson(lines(root+"/adapters/motion-frame-v1.all-contacts.example.ndjson").front()).object();
    const auto native=lines(root+"/tests/fixtures/all-contacts/fallen-doll-playtest.ndjson");
    const auto point=[](const QString& bone) {
        return QJsonObject{{"mode","point"},{"sourceBone",bone},{"originBone",bone},{"contactSemantic","right_hand"}};
    };
    const auto calibrate=[](QJsonObject spec) {
        spec["l0MinMeters"]=.05;spec["l0MaxMeters"]=.25;spec["l0Inverted"]=true;
        spec["l0Normalization"]="generic";
        spec["targetBasis"]=QJsonObject{{"up","+local_y"},{"right","-local_x"}};
        spec["outputAxes"]=QJsonArray{"L0","L1","L2","R0","R1","R2"};
        return spec;
    };
    const auto public_spec=example["participants"].toArray()[0].toObject()["referenceFrames"].toArray()[0].toObject();
    const auto packet=[&](const QJsonObject& spec,const QJsonObject& surface) {
        auto result=example;auto actors=result["participants"].toArray();
        auto ref=actors[0].toObject(),target=actors[1].toObject();
        ref["referenceFrames"]=QJsonArray{spec};target["targetFrames"]=QJsonArray{surface};
        actors[0]=ref;actors[1]=target;result["participants"]=actors;return result;
    };
    for (const bool is_native:{false,true}) {
        for (const QString missing:{"","contactSemantic","sourceBone","originBone"}) {
            Reader reader;
            auto surface=point(is_native?"R_Foot":"hand");
            if (is_native) surface["contactSemantic"]="right_foot";
            if (!missing.isEmpty()) surface.remove(missing);
            if (is_native) {
                for (int i=0;i<3;++i) {
                    auto record=QJsonDocument::fromJson(native[i]).object();
                    if (i<2) {
                        auto trailer=record["trailer"].toObject();
                        if (i==0) trailer["targetFrames"]=QJsonArray{surface};
                        else trailer["referenceFrames"]=QJsonArray{calibrate(trailer["referenceFrames"].toArray()[0].toObject())};
                        record["trailer"]=trailer;
                    }
                    reader.packet(record);
                }
            } else reader.packet(packet(calibrate(public_spec),surface));
            if (missing==u"sourceBone" || missing==u"originBone") {
                require(reader.frames.empty(),"Point must declare both source and origin");
                continue;
            }
            require(reader.frames.size()==1,"Point frame must parse");
            const auto& frame=reader.frames.front();
            const auto& target=frame.participants[is_native?0:1];
            require(target.target_frames.size()==1 && target.target_frames.front().mode=="point" &&
                target.target_frames.front().forward_bone.empty(),"Point must survive without directional landmarks");
            if (missing==u"contactSemantic") continue; // Valid minimal declaration; routing needs a named part.
            ContactRouter router;MotionEngine engine;
            const auto selected=router.route(frame,{});
            require(selected && selected->target_frame->mode=="point" && !selected->l0_reference_length &&
                !selected->l0_activity_window && selected->direct_l0_inverted && selected->direct_l0_min_meters==.05 &&
                selected->direct_l0_max_meters==.25 && selected->target_up_axis=="+local_y" && selected->target_right_axis=="-local_x",
                "Selected point must retain its own reference calibration");
            const auto result=engine.process(*selected);
            require(result.state==MotionState::Active && result.contact.contact_valid && !result.contact.rotation_valid &&
                std::abs(result.raw_axes[0]-.75)<1e-6 && std::abs(result.device_axes[0]-.75)<1e-6,
                "Point depth must use calibrated inverted range without inventing rotation");
            for (int i=3;i<6;++i) require(!selected->active_axes[i] && result.device_axes[i]==.5,"Point rotation must be neutral");
        }
    }
    for (const auto& bad: {QJsonObject{{"l0MinMeters",0}},QJsonObject{{"l0MinMeters",0},{"l0MaxMeters",0}},
        QJsonObject{{"l0Inverted",1}},QJsonObject{{"l0Normalization","unknown"}},
        QJsonObject{{"targetBasis",QJsonObject{{"up","+local_z"},{"right","-local_z"}}}},
        QJsonObject{{"targetBasis",QJsonObject{{"up","bad"}}}}}) {
        auto spec=public_spec;
        for (auto it=bad.begin();it!=bad.end();++it) spec[it.key()]=it.value();
        Reader invalid;invalid.packet(packet(spec,point("hand")));
        require(invalid.frames.empty(),"Invalid per-chain calibration must be rejected");
    }
    for (const auto* mode:{"activity_window","generic","reference_length"}) {
        auto spec=public_spec;spec["l0Normalization"]=mode;
        spec["referenceDirectionBone"]="missing-direction";spec["referenceTipBone"]="missing-tip";
        spec["axisFallback"]=QJsonObject{{"mode","origin_local_x_reference_length"},{"lengthCm",20}};
        auto data=packet(spec,point("hand"));auto actors=data["participants"].toArray();auto ref=actors[0].toObject();
        auto bones=ref["bones"].toArray();auto base=bones[0].toObject();
        base["rot"]=QJsonArray{std::sqrt(.5),0,0,std::sqrt(.5)};bones[0]=base;ref["bones"]=bones;actors[0]=ref;data["participants"]=actors;
        Reader reader;reader.packet(data);require(reader.frames.size()==1,"Fallback declaration must parse");
        ContactRouter router;const auto routed=router.route(reader.frames.front(),{});
        require(routed && routed->l0_activity_window==(QString(mode)==u"activity_window") &&
            routed->l0_reference_length==(QString(mode)==u"reference_length") &&
            std::abs(routed->participants[0].bones.at("Penis09").position.y-.2)<1e-8,
            "Fallback must rotate local X and preserve the normalization mode");
        if (QString(mode)==u"generic") {
            MotionEngine engine;
            require(std::abs(engine.process(*routed).raw_axes[0]-.02/.19)<1e-6,"Generic point must use configured depth range");
        }
    }
}
void all_contact_tests(const QString& root) {
    for(const auto* edition:{"fallen-doll-demo","fallen-doll-playtest"}) {
        Reader reader;
        for(const auto& line:lines(root+"/tests/fixtures/all-contacts/"+edition+".ndjson")) reader.append(line+'\n');
        require(reader.frames.size()==3,"Every all-contact frame must survive native parsing");
        ContactRouter router;ContactConfig config;
        for(const auto& frame:reader.frames) {
            require(frame.all_contacts,"All-contact selection marker was lost");
            require(frame.target_participant_key.empty(),"Legacy alias selection must not consume all-contact candidates");
            std::size_t targets=0,refs=0;
            for(const auto& p:frame.participants) {targets+=p.target_frames.size();refs+=p.reference_frames.size();}
            require(targets==14&&refs>0,"Native nine surfaces and five point fallbacks must reach the router");
            const auto selected=router.route(frame,config);
            require(selected&&selected->target_frame->contact_semantic=="right_foot","Hand-labelled experiment must route actual foot contact");
        }
        const auto final_phase=std::string(edition)=="fallen-doll-demo"?"ending":"special";
        require(reader.frames.front().action_phase=="preparation"&&reader.frames.back().action_phase==final_phase,"Edition-specific experiment sections were lost");
        const auto end_record=QJsonDocument::fromJson(lines(root+"/tests/fixtures/all-contacts/"+edition+".ndjson").back()).object();
        auto waiting=end_record;waiting["frameSequence"]=4;waiting["participantCount"]=0;waiting["state"]="waiting";
        waiting["reason"]="scene_actor_scope_mismatch";waiting["contactSelection"]="all";
        reader.packet(waiting);
        require(reader.frames.size()==4&&reader.frames.back().all_contacts&&!reader.frames.back().action_active,"Empty waiting frame must preserve the all-contact mode");
        require(!router.route(reader.frames.back(),config)&&router.status().reason=="scene_actor_scope_mismatch","Missing scene scope must reset Auto and preserve its diagnostic reason");
        waiting["contactSelection"]="unknown";waiting["frameSequence"]=5;reader.packet(waiting);
        require(reader.frames.size()==4,"Malformed empty-frame selection marker must be rejected");
    }
    Reader reader;
    auto packet=QJsonDocument::fromJson(lines(root+"/adapters/motion-frame-v1.all-contacts.example.ndjson").front()).object();
    reader.packet(packet);
    require(reader.frames.size()==1&&reader.frames.back().all_contacts,"Public all-contact capability must be accepted");
    auto actors=packet["participants"].toArray();auto actor=actors[0].toObject();
    actor["referenceFrames"]=QJsonArray{QJsonObject{{"referenceOriginBone","one"}}};actors[0]=actor;
    packet["participants"]=actors;packet["sequence"]=2;reader.packet(packet);
    require(reader.frames.size()==1,"Incomplete reference declarations must be rejected");
}
void recorded_demo_contact_tests(const QString& root) {
    Reader reader;
    for(const auto& line:lines(root+"/tests/fixtures/all-contacts/demo-desktop-oblique.ndjson")) reader.append(line+'\n');
    require(reader.frames.size()==3,"Recorded Demo frames must survive native parsing");
    ContactRouter router;MotionEngine engine;
    Reader producer;
    for(const auto& line:lines(root+"/tests/fixtures/vaginal-contact/demo.ndjson")) producer.append(line+'\n');
    require(producer.frames.size()==1&&producer.frames.front().target_frame,"Real Demo serializer fixture must declare the entrance basis");
    const auto& calibration=*producer.frames.front().target_frame;
    require(calibration.orientation_bone=="M_Gen"&&calibration.orientation_up_axis=="+local_y"
        &&calibration.orientation_right_axis=="-local_x","Verified Demo rigid entrance axes must survive native parsing");
    ContactRouter calibrated_router;MotionEngine calibrated_engine;
    double previous_pitch=0;
    double minimum_r2=1,maximum_r2=0;
    bool first=true;
    for(const auto& frame:reader.frames) {
        const auto routed=router.route(frame,{});
        require(routed&&router.status().part=="vaginal_origin","Oblique Demo entrance must retain physical vaginal contact");
        require(router.status().distance_meters<.02,"Recorded entrance must remain within two centimetres of the reference segment");
        const auto value=engine.process(*routed);
        require(value.state==MotionState::Active&&value.contact.contact_valid,"Recorded formal experiment must not release on its landmark plane angle");
        require(value.contact.rotation_valid,"Recorded oblique normals must remain valid rotations");
        require(std::abs(value.contact.pitch_degrees)>60,"Recorded fixture must retain its measured oblique direction");
        if(!first) require(std::abs(value.contact.pitch_degrees-previous_pitch)<30,"Oblique direction must not reverse its branch");
        previous_pitch=value.contact.pitch_degrees;first=false;
        for(std::size_t axis=3;axis<6;++axis)
            require(routed->active_axes[axis]&&value.raw_axes[axis]>=0&&value.raw_axes[axis]<=1,"Declared rotations must stay capable and bounded");

        // Reprocess the same measured bones with the orientation portion of
        // the producer's declaration. This older capture has no labial rim
        // bones, so it cannot verify the revised physical entrance position.
        auto corrected=frame;
        for(auto& participant:corrected.participants)for(auto& spec:participant.target_frames) {
            if(participant.catalog_id!="alet-humanoid"||spec.contact_semantic!="vaginal_origin") continue;
            spec.orientation_bone=calibration.orientation_bone;
            spec.orientation_up_axis=calibration.orientation_up_axis;
            spec.orientation_right_axis=calibration.orientation_right_axis;
        }
        const auto calibrated=calibrated_router.route(corrected,{});
        require(calibrated&&calibrated_router.status().part=="vaginal_origin","Rigid direction calibration must retain the physical contact");
        const auto measured=calibrated_engine.process(*calibrated);
        require(measured.contact.rotation_valid,"Recorded rigid entrance direction must remain usable");
        require(std::hypot(measured.contact.roll_degrees,measured.contact.pitch_degrees)<30,
            "The rigid entrance direction must not inherit the torso plane's large tilt");
        require(measured.raw_axes[5]>0&&measured.raw_axes[5]<1,"Recorded R2 must not saturate on the torso-plane error");
        minimum_r2=std::min(minimum_r2,measured.raw_axes[5]);maximum_r2=std::max(maximum_r2,measured.raw_axes[5]);
    }
    require(maximum_r2-minimum_r2>.1,"Rigid entrance calibration must retain measured R2 motion");
}
void recorded_demo_transition_tests(const QString& root) {
    Reader reader;
    for(const auto& line:lines(root+"/tests/fixtures/all-contacts/demo-desktop-transition.ndjson")) reader.append(line+'\n');
    require(reader.frames.size()==222,"Both measured transition/main clips must survive parsing");
    Reader producer;
    for(const auto& line:lines(root+"/tests/fixtures/all-contacts/fallen-doll-demo.ndjson")) producer.append(line+'\n');
    const ReferenceContactFrame* reference=nullptr;
    for(const auto& actor:producer.frames.front().participants)
        if(actor.catalog_id=="male-b-humanoid"&&!actor.reference_frames.empty()) reference=&actor.reference_frames.front();
    require(reference&&reference->direction_bone=="Penis09","Actual producer must declare the whole humanoid reference segment");
    ContactRouter old_router,router;MotionEngine old_engine,engine;
    std::optional<Axes> previous,old_previous;
    std::array<double,6> largest{},old_largest{};
    int main_frames=0,old_losses=0,old_wrong_parts=0;
    for(auto frame:reader.frames) {
        require(frame.capture_monotonic_us.has_value(),"Measured source intervals must survive the fixture");
        frame.monotonic_time=std::chrono::microseconds{*frame.capture_monotonic_us};
        const auto old_route=old_router.route(frame,{});
        const auto old_result=old_route?old_engine.process(*old_route):old_engine.process_missing(frame.monotonic_time);
        // Use the production reference declaration on unchanged measured bones.
        // The recording contains the physical labial pair, not synthetic rims.
        for(auto& actor:frame.participants)for(auto& spec:actor.reference_frames)
            if(actor.catalog_id=="male-b-humanoid") spec.direction_bone=reference->direction_bone;
        const auto routed=router.route(frame,{});
        const auto result=routed?engine.process(*routed):engine.process_missing(frame.monotonic_time);
        if(frame.sequence<335) continue;
        ++main_frames;
        if(!old_route) ++old_losses;
        if(old_router.status().part!="vaginal_origin") ++old_wrong_parts;
        require(routed&&router.status().part=="vaginal_origin"&&result.state==MotionState::Active,
            "Measured main motion must not release or switch to the adjacent entrance");
        require(result.contact.rotation_valid,"Measured main motion must retain valid direction");
        if(previous) for(std::size_t axis=0;axis<6;++axis) {
            largest[axis]=std::max(largest[axis],std::abs(result.raw_axes[axis]-(*previous)[axis]));
            old_largest[axis]=std::max(old_largest[axis],std::abs(old_result.raw_axes[axis]-(*old_previous)[axis]));
        }
        previous=result.raw_axes;old_previous=old_result.raw_axes;
    }
    require(main_frames==201&&old_losses>0&&old_wrong_parts>0,"Recording must reproduce the old loss/adjacent-target defect");
    require(old_largest[1]>.2&&old_largest[5]>.5,"Recording must retain the reported large L1/R2 discontinuities");
    require(largest[0]<.07&&largest[1]<.04&&largest[5]<.05,
        "Unshaped L0/L1/R2 must follow measured motion without the old target-switch jumps");
}
void recorded_erika_grazing_tests(const QString& root) {
    Reader reader;
    for(const auto& line:lines(root+"/tests/fixtures/all-contacts/demo-erika-grazing.ndjson")) reader.append(line+'\n');
    require(reader.frames.size()==70,"Measured Erika clip must survive native parsing");
    ContactRouter router;MotionEngine engine;double minimum_l0=1,maximum_l0=0;
    for(auto frame:reader.frames) {
        frame.monotonic_time=std::chrono::microseconds{*frame.capture_monotonic_us};
        const auto selected=router.route(frame,{});
        require(selected&&router.status().part=="vaginal_origin"&&router.status().contact,
            "A grazing entrance plane must not cause selection of the farther neighbour and release");
        require(router.status().distance_meters<.02,"Recorded Erika entrance must remain physically close to the finite reference");
        const auto value=engine.process(*selected);
        require(value.state==MotionState::Active&&value.contact.contact_valid,"Recorded Erika contact must not release on plane conditioning");
        require(selected->action_phase=="experiment:4","Measured playing-state metadata must remain unchanged");
        minimum_l0=std::min(minimum_l0,value.raw_axes[0]);maximum_l0=std::max(maximum_l0,value.raw_axes[0]);
    }
    require(maximum_l0-minimum_l0>.1,"Stable selection must preserve measured motion rather than freeze output");
}
void recorded_erika_orbit_tests(const QString& root) {
    Reader reader;
    for(const auto& line:lines(root+"/tests/fixtures/all-contacts/demo-erika-orbit.ndjson")) reader.append(line+'\n');
    require(reader.frames.size()==111,"Measured Erika orbit clip must survive native parsing");
    Reader producer;
    for(const auto& line:lines(root+"/tests/fixtures/all-contacts/fallen-doll-demo.ndjson")) producer.append(line+'\n');
    std::string inner;
    for(const auto& actor:producer.frames.front().participants)for(const auto& surface:actor.target_frames)
        if(surface.contact_semantic=="vaginal_origin") inner=surface.contact_interior_bone;
    require(inner=="M_Gen","Actual producer must explicitly declare the inner contact landmark");
    ContactRouter old_router,router;MotionEngine old_engine,engine;
    int old_losses=0,old_returns=0,old_wrong_parts=0;double minimum_l0=1,maximum_l0=0;
    for(auto frame:reader.frames) {
        frame.monotonic_time=std::chrono::microseconds{*frame.capture_monotonic_us};
        const auto old_route=old_router.route(frame,{});
        const auto old_result=old_route?old_engine.process(*old_route):old_engine.process_missing(frame.monotonic_time);
        if(!old_route) ++old_losses;
        if(old_result.state==MotionState::Returning) ++old_returns;
        if(old_router.status().part!="vaginal_origin") ++old_wrong_parts;
        // Unchanged captured bones with the producer's channel declaration.
        // No action-name, phase, coordinate or smoothing override is applied.
        for(auto& actor:frame.participants)for(auto& surface:actor.target_frames)
            if(surface.contact_semantic=="vaginal_origin") surface.contact_interior_bone=inner;
        const auto selected=router.route(frame,{});
        require(selected&&router.status().part=="vaginal_origin"&&router.status().contact,
            "An admitted rotating channel must not switch to the neighbouring opening or release");
        const auto result=engine.process(*selected);
        require(result.state==MotionState::Active&&result.contact.contact_valid,"Router and engine must agree on finite channel contact");
        minimum_l0=std::min(minimum_l0,result.raw_axes[0]);maximum_l0=std::max(maximum_l0,result.raw_axes[0]);
    }
    require(old_losses>0&&old_returns>0&&old_wrong_parts>0,"Recording must reproduce loss, false adjacent selection and return");
    require(maximum_l0-minimum_l0>.05,"The channel must preserve measured orbital motion rather than hold a fixed output");
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    try {
        const QString root = QStringLiteral(MOTION_BRIDGE_SOURCE_DIR);
        public_tests(root);
        virtual_pose_protocol_tests(root);
        activity_window_tests(root);
        vaginal_contact_tests(root);
        contact_model_tests(root);
        framed_tests(argc > 1 ? QString::fromLocal8Bit(argv[1]) : root + "/tests/fixtures/motion-protocol");
        discovery_tests(root);
        action_phase_tests(root);
        point_and_reference_protocol_tests(root);
        all_contact_tests(root);
        mesh_tip_protocol_tests(root);
        recorded_demo_contact_tests(root);
        recorded_demo_transition_tests(root);
        recorded_erika_grazing_tests(root);
        recorded_erika_orbit_tests(root);
        std::cout << "Input protocol integration checks passed: " << checks << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Input protocol test failed after " << checks << " checks: " << error.what() << '\n';
        return 1;
    }
}
