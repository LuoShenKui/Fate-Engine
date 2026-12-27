"""Author a new Creator descriptor with a signed original physical template.
The actual cook is performed by Fate C++ on the committed identity at runtime;
this tool only stages the original template in an existing Creator project.
"""
from pathlib import Path
import json,hashlib,shutil,sys
source,template,out=map(lambda p:Path(p).resolve(),sys.argv[1:])
assert out.parent==source.parent and not out.exists()
dest=source.parent/'physical-template'
assert not dest.exists() and source.parent not in template.parents
doc=json.loads(source.read_text());t=json.loads(template.read_text())
assert 'character' in doc and t['character']['binding']=='player'
manifest=json.loads((template.parent/t['character']['asset_manifest']).read_text())
assert manifest['license']['id']=='Fate-Internal-Original' and 'fate-original' in manifest['semantic']['tags']
assert not t.get('additional_actors')
# The full original template fixture is read-only; only its verified dependency
# closure is copied by the actual native cooking transaction.
shutil.copytree(template.parent,dest)
rel=(dest/template.name).relative_to(source.parent).as_posix()
doc['editor_character_cook_template']={'path':rel,'sha256':hashlib.sha256((dest/template.name).read_bytes()).hexdigest()}
out.write_text(json.dumps(doc,indent=2)+'\n')
print(out)
