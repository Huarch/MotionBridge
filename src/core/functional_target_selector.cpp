#include "motion_bridge/functional_target_selector.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace motion_bridge {
namespace {

[[nodiscard]] double distance_squared(const Vec3 left, const Vec3 right) {
    const auto x = left.x - right.x;
    const auto y = left.y - right.y;
    const auto z = left.z - right.z;
    return x * x + y * y + z * z;
}

[[nodiscard]] const BonePose* find_bone(const Participant& participant, const std::string& name) {
    const auto found = participant.bones.find(name);
    return found == participant.bones.end() ? nullptr : &found->second;
}

void insert_alias(Participant& participant, const BonePose& source, const std::string& alias_name) {
    auto alias = source;
    alias.name = alias_name;
    participant.bones.insert_or_assign(alias_name, std::move(alias));
}

void select_contact_frame(MotionFrame& frame, const Participant& participant, const std::string& source_bone) {
    frame.target_frame.reset();
    const auto found = std::find_if(participant.target_frames.begin(), participant.target_frames.end(),
        [&source_bone](const TargetContactFrame& item) { return item.source_bone == source_bone; });
    if (found != participant.target_frames.end()) frame.target_frame = *found;
}

bool matches(const Participant& participant, const ContactCandidate& candidate) {
    return (candidate.stable_key.empty() || participant.stable_key == candidate.stable_key)
        && (candidate.participant_tag.empty() || participant.participant_tag == candidate.participant_tag)
        && (candidate.catalog_id.empty() || participant.catalog_id == candidate.catalog_id);
}

} // namespace

FunctionalTargetSelector::FunctionalTargetSelector(const std::size_t missing_grace_frames)
    : missing_grace_frames_(missing_grace_frames) {}

bool FunctionalTargetSelector::alias_target(
    MotionFrame& frame,
    const std::vector<std::string>& candidate_bones,
    const std::string& reference_origin_bone,
    const std::string& alias_bone,
    const std::string& preferred_reference_participant,
    const std::unordered_map<std::string, std::vector<std::string>>& candidate_bones_by_reference,
    const std::unordered_map<std::string, std::vector<ContactCandidate>>& contact_pairs_by_reference) {
    frame.target_frame.reset();
    frame.target_participant_key.clear();
    frame.resolved_reference_participant_key.clear();
    frame.target_selection_required = true;
    if (!frame.action_active || (candidate_bones.empty() && contact_pairs_by_reference.empty())) {
        reset();
        return false;
    }
    // A public adapter may omit action.id. Resolve that frame independently
    // so an unnamed action cannot retain another frame's target binding.
    if (frame.action_id.empty()) reset();
    if (action_id_ != frame.action_id) {
        reset();
        action_id_ = frame.action_id;
    }

    Participant* reference = nullptr;
    const BonePose* origin = nullptr;
    for (auto& participant : frame.participants) {
        if (!preferred_reference_participant.empty() && participant.stable_key != preferred_reference_participant) continue;
        if (preferred_reference_participant.empty() && !contact_pairs_by_reference.empty()
            && !contact_pairs_by_reference.contains(participant.stable_key)) continue;
        if (const auto* candidate = find_bone(participant, reference_origin_bone)) {
            reference = &participant;
            origin = candidate;
            break;
        }
    }
    if (reference == nullptr || origin == nullptr) return false;
    frame.resolved_reference_participant_key = reference->stable_key;

    const auto exact_candidates = candidate_bones_by_reference.find(reference->stable_key);
    const auto exact_pairs = contact_pairs_by_reference.find(reference->stable_key);
    if (!contact_pairs_by_reference.empty() && exact_pairs == contact_pairs_by_reference.end()) return false;
    const auto& active_pairs = exact_pairs == contact_pairs_by_reference.end()
        ? std::vector<ContactCandidate>{} : exact_pairs->second;
    const auto& active_candidates = exact_candidates != candidate_bones_by_reference.end()
        && !exact_candidates->second.empty()
        ? exact_candidates->second
        : candidate_bones;

    if (!active_pairs.empty() && !participant_key_.empty()) {
        const auto previous_owner = std::find_if(frame.participants.begin(), frame.participants.end(),
            [this](const Participant& item) { return item.stable_key == participant_key_; });
        if (previous_owner != frame.participants.end()
            && !std::any_of(active_pairs.begin(), active_pairs.end(), [&](const ContactCandidate& item) {
                return item.bone == bone_name_ && matches(*previous_owner, item);
            })) {
            participant_key_.clear();
            bone_name_.clear();
            missing_frames_ = 0;
        }
    }

    const auto selected_is_still_allowed = active_pairs.empty()
        ? std::find(active_candidates.begin(), active_candidates.end(), bone_name_) != active_candidates.end()
        : std::any_of(active_pairs.begin(), active_pairs.end(), [this](const ContactCandidate& item) {
            return item.bone == bone_name_;
        });
    if (!participant_key_.empty() && !bone_name_.empty() && selected_is_still_allowed) {
        for (auto& participant : frame.participants) {
            if (participant.stable_key != participant_key_) continue;
            if (!active_pairs.empty() && !std::any_of(active_pairs.begin(), active_pairs.end(),
                    [&participant, this](const ContactCandidate& item) {
                        return item.bone == bone_name_ && matches(participant, item);
                    })) break;
            if (const auto* selected = find_bone(participant, bone_name_)) {
                insert_alias(participant, *selected, alias_bone);
                select_contact_frame(frame, participant, bone_name_);
                frame.target_participant_key = participant.stable_key;
                missing_frames_ = 0;
                return true;
            }
            break;
        }
        // A single incomplete frame must not make the bridge jump to another
        // hand, foot or participant. The realtime safety path holds output
        // during this short grace period.
        if (++missing_frames_ <= missing_grace_frames_) return false;
        participant_key_.clear();
        bone_name_.clear();
        missing_frames_ = 0;
    }

    if (!active_pairs.empty()) {
        for (const auto& pair : active_pairs) {
            Participant* selected_owner = nullptr;
            const BonePose* selected = nullptr;
            auto best_distance = std::numeric_limits<double>::infinity();
            for (auto& participant : frame.participants) {
                if (&participant == reference || !matches(participant, pair)) continue;
                const auto* candidate = find_bone(participant, pair.bone);
                if (candidate == nullptr) continue;
                const auto distance = distance_squared(origin->position, candidate->position);
                if (distance < best_distance) {
                    selected_owner = &participant;
                    selected = candidate;
                    best_distance = distance;
                }
            }
            if (selected_owner == nullptr) continue;
            participant_key_ = selected_owner->stable_key;
            bone_name_ = pair.bone;
            insert_alias(*selected_owner, *selected, alias_bone);
            select_contact_frame(frame, *selected_owner, pair.bone);
            frame.target_participant_key = participant_key_;
            return true;
        }
        return false;
    }

    // The game adapter sends functional bones in user-visible priority order
    // (for example R_Hand before L_Hand). Honour that order. Distance only
    // resolves the same functional bone across multiple participants.
    for (const auto& candidate_name : active_candidates) {
        Participant* selected_owner = nullptr;
        const BonePose* selected = nullptr;
        auto best_distance = std::numeric_limits<double>::infinity();
        for (auto& participant : frame.participants) {
            if (&participant == reference) continue;
            const auto* candidate = find_bone(participant, candidate_name);
            if (candidate == nullptr) continue;
            const auto current_distance = distance_squared(origin->position, candidate->position);
            if (current_distance < best_distance) {
                best_distance = current_distance;
                selected_owner = &participant;
                selected = candidate;
            }
        }
        if (selected_owner == nullptr || selected == nullptr) continue;
        participant_key_ = selected_owner->stable_key;
        bone_name_ = candidate_name;
        insert_alias(*selected_owner, *selected, alias_bone);
        select_contact_frame(frame, *selected_owner, candidate_name);
        frame.target_participant_key = participant_key_;
        return true;
    }
    return false;
}

void FunctionalTargetSelector::reset() {
    missing_frames_ = 0;
    action_id_.clear();
    participant_key_.clear();
    bone_name_.clear();
}

const std::string& FunctionalTargetSelector::selected_participant() const noexcept { return participant_key_; }
const std::string& FunctionalTargetSelector::selected_bone() const noexcept { return bone_name_; }

} // namespace motion_bridge
