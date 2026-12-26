"""Temporary workspaces with inherited Windows ACLs, including restricted CI tokens."""

import os
from pathlib import Path
import shutil
import stat
import tempfile
import uuid


def remove_read_only(function, path, error):
    """Git writes its objects read-only, and Windows refuses to delete such files: make writable, then retry."""
    if not isinstance(error, PermissionError):
        raise error
    os.chmod(path, os.stat(path).st_mode | stat.S_IWRITE)
    function(path)


class TemporaryDirectory:
    def __init__(self, prefix="gyo-ci-"):
        # Python 3.13's mode=0700 creates an owner-only Windows ACL that can
        # exclude the restricted token running the same process. Normal mkdir
        # inherits the user's temporary directory permissions instead.
        self.parent = Path(tempfile.gettempdir()).resolve()
        self.path = self.parent / (prefix + uuid.uuid4().hex)
        self.path.mkdir()
        self.name = str(self.path)

    def cleanup(self):
        target = self.path.resolve()
        if target.parent != self.parent or target.name != self.path.name:
            raise RuntimeError("Refusing cleanup outside this temporary workspace")
        if target.exists():
            shutil.rmtree(target, onexc=remove_read_only)

    def __enter__(self):
        return self.name

    def __exit__(self, *args):
        self.cleanup()
