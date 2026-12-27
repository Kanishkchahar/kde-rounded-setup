"""Independent notification and popup artwork; never writes KWin/global settings."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from compatibility import window_effect_loaded
from master import active_theme, enabled, locked, PAUSED, THEME
from menu_frame import MENU_FRAME, restore_menu_frame

ROOT = Path(__file__).resolve().parents[1]
STATE = Path(os.environ.get('XDG_STATE_HOME', Path.home()/'.local/state'))/'kde-rounded-setup'
DATA = Path(os.environ.get('XDG_DATA_HOME', Path.home()/'.local/share'))
DEST = DATA/'plasma/desktoptheme/Default-Rounded-Popups'
VARIANTS = ('', 'solid/', 'opaque/', 'translucent/')

def read_json(path):
    if not path.exists():
        return {}
    value = json.loads(path.read_text())
    if not isinstance(value, dict):
        raise ValueError('Expected an object in '+str(path))
    return value

def validate(value):
    if set(value) != {'radius', 'glass', 'transparency'}:
        raise ValueError('Expected corner, background and transparency values')
    if value['radius'] not in ('square','small','medium','large') or type(value['glass']) is not bool:
        raise ValueError('Invalid appearance choice')
    if type(value['transparency']) is not int or not 0 <= value['transparency'] <= 100:
        raise ValueError('Invalid transparency')
    return value

def settings():
    legacy = read_json(STATE/'preset.json')
    default = dict(radius=legacy.get('radius','large'), glass=legacy.get('finish','glass')=='glass', transparency=legacy.get('transparency',16))
    saved = read_json(STATE/'surfaces.json')
    return {name:validate(saved.get(name,default.copy())) for name in ('notifications','popups')}

def notification_ready():
    manifest=read_json(STATE/'user-notifications.json')
    if not manifest.get('separateStyle'):
        return False
    target=manifest.get('target')
    if not target or not Path(target).is_file():
        return False
    try:
        methods = subprocess.check_output(['qdbus6', 'org.kde.plasmashell', '/RoundedSetup'],
                                          stderr=subprocess.DEVNULL, timeout=3, text=True)
        return 'org.kde.roundedsetup.refreshRoundedStyles' in methods
    except (OSError, subprocess.SubprocessError):
        return False

def render(theme, category, value):
    """Overlay one category without touching the other category's bytes."""
    validate(value)
    with tempfile.TemporaryDirectory() as temporary:
        stage = Path(temporary)
        for variant in VARIANTS:
            target = stage/variant/'dialogs/background.svgz'
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(ROOT/'assets/plasma/Default-Rounded-Popups/dialogs/background.svgz',target)
        if category == 'popups':
            for variant in VARIANTS:
                target = stage/variant/'widgets/tooltip.svgz'
                if target == stage / MENU_FRAME:
                    continue
                target.parent.mkdir(parents=True,exist_ok=True)
                shutil.copy2(ROOT/'assets/plasma/Default-Rounded-Popups/dialogs/background.svgz',target)
        subprocess.run([sys.executable,str(ROOT/'scripts/adapt-colors.py'),str(stage),
                        value['radius'],'system',
                        'glass' if value['glass'] else 'solid',str(value['transparency']),
                        read_json(STATE/'preset.json').get('tooltipRadius','follow')],check=True)
        for source in stage.rglob('*.svgz'):
            relative=source.relative_to(stage)
            if category=='notifications':
                relative=relative.with_name('rounded-notification.svgz')
            target=theme/relative
            target.parent.mkdir(parents=True,exist_ok=True)
            # An SVG with the same name takes precedence over SVGZ in some loaders.
            target.with_suffix('.svg').unlink(missing_ok=True)
            shutil.copy2(source,target)
        if category == 'popups':
            restore_menu_frame(theme)

def overlay(theme, preserve_popups=True):
    values=settings()
    render(theme,'notifications',values['notifications'])
    if preserve_popups and (STATE/'surfaces.json').exists():
        render(theme,'popups',values['popups'])

def prepare():
    """Upgrade artwork paths without changing the user's existing appearance."""
    if not DEST.is_dir():
        return
    values=settings()
    for variant in VARIANTS:
        target=DEST/variant/'dialogs/rounded-notification.svgz'
        source=DEST/variant/'dialogs/background.svgz'
        if not target.exists() and source.exists():
            shutil.copy2(source,target)
    if not (STATE/'surfaces.json').exists():
        STATE.mkdir(parents=True,exist_ok=True)
        temporary=STATE/'surfaces.tmp'
        temporary.write_text(json.dumps(values,indent=2))
        temporary.replace(STATE/'surfaces.json')

def apply(category,value):
    if category not in ('notifications','popups'):
        raise ValueError('Unknown surface')
    validate(value)
    if not DEST.is_dir():
        raise ValueError('Install Rounded Setup before applying surface styles.')
    if not notification_ready():
        raise ValueError('Install the updated notification applet first, then sign out and back in.')
    if active_theme() != THEME:
        raise ValueError('Select Default Rounded Popups in System Settings → Plasma Style, then reopen Rounded Setup.')
    values=settings()
    values[category]=value
    with tempfile.TemporaryDirectory(dir=STATE) as temporary:
        backup=Path(temporary)/'before'
        staged=Path(temporary)/'after'
        shutil.copytree(DEST,backup)
        shutil.copytree(DEST,staged)
        # Keep notifications unchanged on the first popup-only edit.
        for variant in VARIANTS:
            target=staged/variant/'dialogs/rounded-notification.svgz'
            source=staged/variant/'dialogs/background.svgz'
            if not target.exists() and source.exists():
                shutil.copy2(source,target)
        render(staged,category,value)
        changed=[]
        record=STATE/'surfaces.json'
        old=record.read_bytes() if record.exists() else None
        try:
            for source in staged.rglob('*'):
                if not source.is_file():
                    continue
                relative=source.relative_to(staged)
                target=DEST/relative
                if target.exists() and target.read_bytes()==source.read_bytes():
                    continue
                changed.append(relative)
                target.parent.mkdir(parents=True,exist_ok=True)
                temp=target.with_suffix('.new')
                shutil.copy2(source,temp)
                temp.replace(target)
            for relative in [p.relative_to(backup) for p in backup.rglob('*.svg') if not (staged/p.relative_to(backup)).exists()]:
                changed.append(relative)
                (DEST/relative).unlink()
            temp=record.with_suffix('.tmp')
            temp.write_text(json.dumps(values,indent=2))
            temp.replace(record)
            subprocess.run(['plasma-apply-desktoptheme','Default-Rounded-Popups'],check=True,capture_output=True)
            try:
                result = subprocess.run(['qdbus6','org.kde.plasmashell','/RoundedSetup',
                                         'org.kde.roundedsetup.refreshRoundedStyles'],
                                        check=True, capture_output=True, text=True, timeout=5)
                if result.stdout.strip() != 'true':
                    raise ValueError('Plasma could not refresh the popup artwork.')
            except (OSError,subprocess.SubprocessError) as error:
                raise ValueError('Plasma needs to load the updated settings support. Sign out and back in, then try again.') from error
        except Exception:
            for relative in changed:
                if (backup/relative).exists():
                    shutil.copy2(backup/relative,DEST/relative)
                else:
                    (DEST/relative).unlink(missing_ok=True)
            if old is None: record.unlink(missing_ok=True)
            else: record.write_bytes(old)
            if shutil.which('qdbus6'):
                subprocess.run(['qdbus6','org.kde.plasmashell','/RoundedSetup',
                                'org.kde.roundedsetup.refreshRoundedStyles'],capture_output=True)
            raise

if __name__=='__main__':
    try:
        command=sys.argv[1]
        if command=='read':
            try:
                active = active_theme() == THEME
            except (OSError, ValueError, subprocess.SubprocessError):
                active = None
            print(json.dumps(dict(settings(), available=notification_ready(), roundedTheme=active,
                                  windowsLive=window_effect_loaded(), enabled=enabled() and not PAUSED.exists())))
        elif command in ('overlay','install-overlay'): overlay(Path(sys.argv[2]),command=='overlay')
        elif command=='prepare': prepare()
        elif command=='apply':
            with locked():
                if not enabled() or PAUSED.exists():
                    raise ValueError('Rounded Setup is off. Turn it on before applying changes.')
                apply(sys.argv[2],json.loads(sys.argv[3]))
        else: raise ValueError('Use read, overlay DIRECTORY or apply CATEGORY JSON')
    except (ValueError,OSError,subprocess.SubprocessError) as error:
        sys.exit(str(error))
