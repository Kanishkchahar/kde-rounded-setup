"""Exercise portable looks and systemd scheduling without touching the desktop."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "scripts"))
with tempfile.TemporaryDirectory() as directory:
    for key in ("HOME","XDG_CONFIG_HOME","XDG_DATA_HOME","XDG_STATE_HOME"):
        os.environ[key] = directory
    import profiles as p
    from looks import LOOKS
    assert p.period("07:00","19:00","07:00") == "day"
    assert p.period("07:00","19:00","19:00") == "night"
    assert p.period("22:00","06:00","00:00") == "day"
    assert p.period("22:00","06:00","13:30") == "night"
    for value in LOOKS.values():
        assert p.validate(value) == value
    demo = LOOKS["Match the demo"]
    assert demo["windowBlur"] and not demo["blur"]
    assert demo["advanced"]["activePrimaryAlpha"] == 230
    assert demo["advanced"]["inactivePrimaryAlpha"] == 140
    assert not {"appRules", "inclusions", "exclusions"} & demo["advanced"].keys()
    file = Path(directory)/"untrusted.json"
    for value in (dict(LOOKS["Glass"], blur=5), dict(demo, blur=True, windowBlur="false"), dict(LOOKS["Soft"],tooltipRadius="invalid"),
                  dict(LOOKS["Soft"],advanced={"appRules": '{"app":{"radius":101,"width":1}}'}),
                  dict(LOOKS["Glass"], advanced={"arbitrary":True})):
        file.write_text(json.dumps(value))
        result = subprocess.run([sys.executable, p.__file__, "import", file], capture_output=True)
        assert result.returncode != 0 and file.read_text() == json.dumps(value)
    p.RUNTIME.parent.mkdir(parents=True)
    p.RUNTIME.symlink_to(root)
    (p.STATE/"profiles.json").write_text(json.dumps(LOOKS))
    with patch.object(p, "systemctl") as ctl:
        p.configure("07:00","19:00","Minimal","Glass")
        assert "07:00:00" in (p.UNITS/p.TIMER).read_text()
        saved = p.SCHEDULE.read_bytes()
        ctl.side_effect = [None, None, subprocess.CalledProcessError(1, "restart"), None, None]
        try:
            p.configure("08:00","20:00","Soft","Glass")
            raise AssertionError("Expected a failed restart")
        except subprocess.CalledProcessError:
            pass
        assert p.SCHEDULE.read_bytes() == saved
        ctl.side_effect = None
        with patch.object(p,"enabled",return_value=True), patch.object(p,"active_theme",return_value=p.THEME), \
                patch.object(p.subprocess,"run") as run:
            p.tick()
            assert "--window-settings" in run.call_args.args[0]
            run.reset_mock()
            p.SCHEDULE.write_text(json.dumps(dict(dayStart="07:00", nightStart="19:00", day=demo, night=demo)))
            p.tick()
            assert "--window-blur" in run.call_args.args[0]
            run.reset_mock()
            for switch, expected in ((False, "--plasma-blur"), (True, "--blur"), (None, "--blur")):
                look = dict(demo, blur=True, windowBlur=switch)
                if switch is None:
                    del look["windowBlur"]
                p.SCHEDULE.write_text(json.dumps(dict(dayStart="07:00", nightStart="19:00", day=look, night=look)))
                p.tick()
                assert expected in run.call_args.args[0]
                run.reset_mock()
            p.PAUSED.touch()
            p.tick()
            run.assert_not_called()
        p.disable()
        assert not p.SCHEDULE.exists() and not (p.UNITS/p.TIMER).exists()
print("Portable profiles, validation, local time, rollback and pause passed")
