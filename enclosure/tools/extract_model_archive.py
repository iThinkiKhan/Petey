"""Extract agent-built CAD archives after checking all member destinations."""
from pathlib import Path,PurePosixPath
import sys,zipfile,stat
archive=Path(sys.argv[1]).resolve();target=Path(sys.argv[2]).resolve()
with zipfile.ZipFile(archive) as package:
    members=package.infolist()
    for member in members:
        name=PurePosixPath(member.filename)
        assert not name.is_absolute() and '..' not in name.parts
        if len(sys.argv)>3:assert name.parts[0]==sys.argv[3]
        destination=(target/Path(*name.parts)).resolve()
        assert destination.is_relative_to(target)
        assert not stat.S_ISLNK(member.external_attr>>16)
    target.mkdir(parents=True,exist_ok=True)
    package.extractall(target)
print(f'Extracted {len(members)} checked CAD entries into {target}')
