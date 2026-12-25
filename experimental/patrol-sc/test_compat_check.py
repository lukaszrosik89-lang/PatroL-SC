import copy
import hashlib
import json
import unittest
from compat_check import baseline, compare, evidence_pairs, REQUIRED, classify, REPORTED_61042
from unittest.mock import patch
from pathlib import Path
from contextlib import redirect_stdout
from io import StringIO
import compat_check

def fixture():
    # Entirely synthetic hashes and sizes, no vendor bytes.
    evidence = {n: {"size": i * 4096, "sha256": hashlib.sha256(n.encode()).hexdigest()}
                for i, n in enumerate(REQUIRED, 1)}
    stock = {n: v["sha256"] for n,v in evidence.items()}
    parts = [(n, 4096*i, evidence[n]["size"]) for i,n in enumerate(REQUIRED)]
    return f"STOCK = {stock!r}\nPARTS = {parts!r}\n", evidence

class TestEvidence(unittest.TestCase):
    def setUp(self):
        src,self.evidence = fixture()
        self.expected = baseline(src)
    def test_exact(self): self.assertEqual(set(compare(self.expected,self.evidence).values()),{"MATCH"})
    def test_each_component(self):
        for name in REQUIRED:
            with self.subTest(name=name):
                other=copy.deepcopy(self.evidence);other[name]["sha256"]="f"*64
                r=compare(self.expected,other)
                self.assertEqual(r[name],"FINGERPRINT_MISMATCH")
                self.assertEqual(list(r.values()).count("MATCH"),3)
    def test_size(self):
        other=copy.deepcopy(self.evidence);other["APP2"]["size"]+=1
        self.assertEqual(compare(self.expected,other)["APP2"],"SIZE_MISMATCH")
    def test_missing_extra(self):
        for other in ({},dict(self.evidence,EXTRA={}),{k:v for k,v in self.evidence.items() if k!="SPL"}):
            with self.assertRaises(ValueError): compare(self.expected,other)
    def test_bad_fields(self):
        for val in (True,-1,"4096",None):
            other=copy.deepcopy(self.evidence);other["APP2"]["size"]=val
            with self.assertRaises(ValueError):compare(self.expected,other)
        for val in (None,"bad","A"*64,"a"*65):
            other=copy.deepcopy(self.evidence);other["SPL"]["sha256"]=val
            with self.assertRaises(ValueError):compare(self.expected,other)
        other=copy.deepcopy(self.evidence);other["SPL"]["key"]="never"
        with self.assertRaises(ValueError):compare(self.expected,other)
    def test_duplicate_json(self):
        with self.assertRaises(ValueError):
            json.loads('{"SPL":{}, "SPL":{}}',object_pairs_hook=evidence_pairs)
    def test_no_execution(self):
        src,e=fixture()
        self.assertEqual(baseline("raise RuntimeError('not executed')\n"+src),e)
    def test_duplicate_baseline(self):
        src,_=fixture()
        with self.assertRaises(ValueError):baseline(src+"\nSTOCK = {}")
    def test_no_stock(self):
        with self.assertRaises(ValueError):baseline("PARTS=[]")
class TestReportedVariant(unittest.TestCase):
    def setUp(self):
        src, self.frozen = fixture()
        self.src = src
        self.reported = {n: {"size": self.frozen[n]["size"], "sha256": REPORTED_61042[n]} for n in REQUIRED}
    def test_complete_match_is_reported_not_authorized(self):
        self.assertEqual(classify(self.frozen, self.reported)[0], "REPORTED_6.10.42")
        self.assertEqual(classify(self.frozen, self.frozen)[0], "FROZEN_BASELINE")
    def test_mixed_partitions_never_match(self):
        import itertools
        for k in range(1, len(REQUIRED)):
            for names in itertools.combinations(REQUIRED, k):
                mixed = copy.deepcopy(self.reported)
                for name in names: mixed[name] = self.frozen[name]
                self.assertEqual(classify(self.frozen, mixed)[0], "UNVERIFIED")
    def test_changed_size_and_hash(self):
        for name in REQUIRED:
            for field, value in (("size", 0), ("sha256", "0"*64)):
                bad = copy.deepcopy(self.reported)
                bad[name][field] = value
                self.assertEqual(classify(self.frozen, bad)[0], "UNVERIFIED")
    def test_main_status_codes(self):
        for evidence, code, label in ((self.frozen, 0, "FROZEN_BASELINE_MATCH"),
                (self.reported, 3, "REPORTED_6.10.42_MATCH"),
                (dict(self.reported, SPL=self.frozen["SPL"]), 1, "UNVERIFIED")):
            out = StringIO()
            with patch.object(Path, "open", side_effect=[StringIO(self.src), StringIO(json.dumps(evidence))]), redirect_stdout(out):
                self.assertEqual(compat_check.main(["placeholder.json"]), code)
            self.assertIn(label, out.getvalue())
            if code == 3:
                self.assertIn("composer remains blocked", out.getvalue())

if __name__=="__main__":unittest.main()

