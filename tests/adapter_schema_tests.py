"""Validate shipped public wire examples and structural rejection boundaries.

Run with Python and jsonschema installed. Runtime/semantic tests live in the
C++ input protocol suite; JSON Schema cannot check quaternion norms, references,
or participant identity uniqueness.
"""

import copy
import json
from pathlib import Path
import unittest

from jsonschema import Draft202012Validator


ROOT = Path(__file__).resolve().parents[1]
SCHEMA = json.loads((ROOT / "adapters/motion-frame-v1.schema.json").read_text(encoding="utf-8-sig"))


class AdapterSchemaTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        Draft202012Validator.check_schema(SCHEMA)
        cls.validator = Draft202012Validator(SCHEMA)
        cls.frame = json.loads((ROOT / "adapters/motion-frame-v1.extended.example.ndjson")
                               .read_text(encoding="utf-8-sig").splitlines()[0])

    def assertInvalid(self, frame):
        self.assertTrue(list(self.validator.iter_errors(frame)))

    def test_shipped_examples(self):
        files = list((ROOT / "adapters").glob("motion-frame-v1*.ndjson"))
        self.assertGreaterEqual(len(files), 2)
        for path in files:
            for index, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
                if line.strip():
                    with self.subTest(file=path.name, line=index):
                        self.validator.validate(json.loads(line))

    def test_missing_required_fields(self):
        for field in SCHEMA["required"]:
            frame = copy.deepcopy(self.frame)
            del frame[field]
            with self.subTest(field=field):
                self.assertInvalid(frame)

    def test_all_contact_reference_declarations(self):
        frame=json.loads((ROOT/'adapters/motion-frame-v1.all-contacts.example.ndjson').read_text(encoding='utf-8'))
        self.validator.validate(frame)
        frame['participants'][1]['targetFrames']=[{'mode':'point','sourceBone':'hand','originBone':'hand','contactSemantic':'right_hand'}]
        self.validator.validate(frame)
        del frame['participants'][0]['referenceFrames'][0]['referenceTipBone']
        self.assertInvalid(frame)
        frame['contactSelection']='first'
        self.assertInvalid(frame)

    def test_finite_foot_surface(self):
        frame=copy.deepcopy(self.frame)
        surface=frame['participants'][2]['targetFrames'][0]
        surface.update(mode='foot_surface',contactSemantic='right_foot')
        self.validator.validate(frame)
        surface['contactSemantic']='right_hand'
        self.assertInvalid(frame)
        surface['contactSemantic']='right_foot';surface['secondaryOriginBone']='other-foot'
        self.assertInvalid(frame)

    def test_counter_boundaries(self):
        for field in ("sequence", "monotonicUs"):
            for value in (-1, 0.5, "1", True, 9007199254740992):
                frame = copy.deepcopy(self.frame)
                frame[field] = value
                with self.subTest(field=field, value=value):
                    self.assertInvalid(frame)

    def test_invalid_state_and_axes(self):
        frame = copy.deepcopy(self.frame)
        frame["state"] = "unknown"
        self.assertInvalid(frame)
        for axes in (["L0", "L0"], ["L3"], "L0"):
            frame = copy.deepcopy(self.frame)
            frame["directGeometry"]["outputAxes"] = axes
            self.assertInvalid(frame)

    def test_identity_and_bone_shapes(self):
        frame = copy.deepcopy(self.frame)
        frame["participants"][0]["stableKey"] = ""
        self.assertInvalid(frame)
        for field, value in (("pos", [1, 2]), ("rot", [0, 0, 1]), ("name", "")):
            frame = copy.deepcopy(self.frame)
            frame["participants"][0]["bones"][0][field] = value
            self.assertInvalid(frame)

    def test_pair_requires_reference_and_bone(self):
        frame = copy.deepcopy(self.frame)
        frame["contactPairs"][0]["reference"] = {}
        self.assertInvalid(frame)
        frame = copy.deepcopy(self.frame)
        del frame["contactPairs"][0]["target"]["bone"]
        self.assertInvalid(frame)

    def test_optional_extensions_and_capability_names_are_structurally_allowed(self):
        frame = copy.deepcopy(self.frame)
        frame["futureDiagnostics"] = {"value": 1}
        frame["requiredCapabilities"] = ["future-feature/v2"]
        # The schema describes the type. The receiver, not this schema, must
        # reject an unsupported required capability.
        self.validator.validate(frame)

    def test_contact_semantic_is_optional_typed_and_forward_compatible(self):
        frame = copy.deepcopy(self.frame)
        surface = frame["participants"][2]["targetFrames"][0]
        for semantic in ("vaginal_origin", "future-contact-model", ""):
            surface["contactSemantic"] = semantic
            self.validator.validate(frame)
        for semantic in (False, 1, {}, []):
            surface["contactSemantic"] = semantic
            self.assertInvalid(frame)

    def test_contact_orientation_fields(self):
        frame = copy.deepcopy(self.frame)
        surface = frame["participants"][2]["targetFrames"][0]
        surface.update(orientationOriginBone="Head", orientationBone="Hand",
                       orientationUpAxis="+local_z", orientationRightAxis="-local_y",
                       secondaryOriginBone="OtherHand", l0MinMeters=.08, l0MaxMeters=.27)
        self.validator.validate(frame)
        surface['contactInteriorBone']='Inner'
        self.validator.validate(frame)
        for field, value in (("orientationOriginBone", False), ("orientationBone", []),
                             ("orientationUpAxis", "+local_w"), ("orientationRightAxis", "+X"),
                             ("secondaryOriginBone", {}), ("l0MinMeters", ".08"), ("contactInteriorBone", False)):
            malformed = copy.deepcopy(frame)
            malformed["participants"][2]["targetFrames"][0][field] = value
            with self.subTest(field=field):
                self.assertInvalid(malformed)
        for field in ("l0MinMeters", "l0MaxMeters"):
            malformed = copy.deepcopy(frame)
            del malformed["participants"][2]["targetFrames"][0][field]
            self.assertInvalid(malformed)


if __name__ == "__main__":
    unittest.main()
