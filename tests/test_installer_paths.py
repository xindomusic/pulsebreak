"""Execute the production installer with stub extraction/relaunch commands."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest


class InstallerPathsTest(unittest.TestCase):
    def test_metacharacters_remain_literal_and_bundle_is_replaced(self):
        source = (Path(__file__).resolve().parents[1] / "scripts/updater.gd").read_text()
        script = re.search(r'static func installer_script\(\).*?return """(.*?)"""', source, re.S).group(1)
        with tempfile.TemporaryDirectory(prefix="pulsebreak-installer-") as tmp:
            root = Path(tmp)
            commands = root / "bin"
            commands.mkdir()
            for name, body in {
                "ditto": 'cp -R "$3" "$4/Pulsebreak.app"',
                "open": 'printf "%s" "$1" > "$OPEN_RECORD"',
            }.items():
                command = commands / name
                command.write_text("#!/bin/sh\nset -eu\n" + body + "\n")
                command.chmod(0o755)
            unusual = root / "space 'quote' $(touch INJECTED) `touch BACKTICK` $HOME"
            unusual.mkdir()
            bundle = unusual / "Pulsebreak.app"
            bundle.mkdir()
            (bundle / "old").write_text("old version")
            archive = unusual / "download"
            archive.mkdir()
            (archive / "new").write_text("new version")
            installer = root / "install.sh"
            installer.write_text(script)
            env = dict(os.environ, PATH=f"{commands}:/usr/bin:/bin", OPEN_RECORD=str(root / "opened"))
            subprocess.run(["/bin/sh", str(installer), "2147483647", str(unusual / "staging"), str(bundle), str(archive)], cwd=root, env=env, check=True)
            self.assertEqual((bundle / "new").read_text(), "new version")
            self.assertFalse((bundle / "old").exists())
            self.assertEqual((root / "opened").read_text(), str(bundle))
            self.assertFalse((root / "INJECTED").exists())
            self.assertFalse((root / "BACKTICK").exists())
            self.assertFalse(Path(str(bundle) + ".old").exists())


if __name__ == "__main__":
    unittest.main()
