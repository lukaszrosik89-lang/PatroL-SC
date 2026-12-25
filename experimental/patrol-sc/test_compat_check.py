import copy
import hashlib
import json
import unittest
from compat_check import baseline, compare, evidence_pairs, REQUIRED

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
if __name__=="__main__":unittest.main()
