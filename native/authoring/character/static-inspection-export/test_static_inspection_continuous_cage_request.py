import copy,unittest
from static_inspection_continuous_cage_request import SCHEMA,validate,domain

def request():
    return {"schema":SCHEMA,"neutral_sha256":"a"*64,"candidate_sha256":"b"*64,"roles":[{"role":r,"object":r} for r in ("Skin","LeftEye","RightEye")],"editable_raw_faces":[0,1,2,3],"landmarks":[{"id":"explicit","triangle":0,"vertices":[0,1,2],"barycentric":[.25,.25,.5]}],"artist_intent":"controlled abstract only"}

class TestRequest(unittest.TestCase):
    def test_pins_and_landmarks(self):
        r=request();self.assertEqual(validate(r),r)
        for field,value in (("candidate_sha256","a"*64),("editable_raw_faces",[0,0]),("artist_intent",""),("landmarks",[dict(r["landmarks"][0],barycentric=[0,.2,.2])]),("landmarks",[dict(r["landmarks"][0],vertices=[0,0,2])]),("roles",r["roles"][:2])):
            q=copy.deepcopy(r);q[field]=value
            with self.assertRaises(ValueError):validate(q)
    def test_actual_domain_complement(self):
        # Octahedron: four upper triangles around source vertex 0;
        # lower fan remains exact with shared equatorial boundary.
        faces=[[0,1,2],[0,2,3],[0,3,4],[0,4,1],[5,2,1],[5,3,2],[5,4,3],[5,1,4]]
        protected,boundary,edges=domain(faces,[0,1,2,3])
        self.assertEqual(protected,{1,2,3,4,5});self.assertEqual(boundary,{1,2,3,4});self.assertEqual(len(edges),12)
        for bad,sel in ((faces[:-1],[0,1,2,3]),(faces,[0,6]),(faces,list(range(8))),(faces,[0]),([faces[0][::-1],*faces[1:]],[0,1,2,3])):
            with self.assertRaises(ValueError):domain(bad,sel)
if __name__=="__main__":unittest.main()
