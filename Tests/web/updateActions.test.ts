import assert from 'node:assert/strict';
import { test } from 'node:test';
import type { UpdateBackend, UpdateRelease, UpdateStatus } from '../../web/backend.ts';
import type { MenuItem } from '../../web/editor/Menu.tsx';
import { openRelease, releaseScreen, updateMenuItems } from '../../web/editor/updateActions.ts';

const backendWith = (status: UpdateStatus) => {
  const calls: string[] = [];
  const updates: UpdateBackend = {
    status: () => status,
    onStatus: () => () => {},
    openPage: () => void calls.push('openPage'),
    setChecking: (checking) => void calls.push(`setChecking ${checking}`),
    showRelease: async () => void calls.push('showRelease'),
    download: () => void calls.push('download'),
    cancelDownload: () => void calls.push('cancelDownload'),
    showDownloaded: () => void calls.push('showDownloaded'),
  };
  return { updates, calls };
};

const labels = (items: MenuItem[]) => items.map((item) => (item.kind === 'separator' ? '-' : item.label));

const select = (items: MenuItem[], label: string) => {
  const item = items.find((entry) => entry.kind === 'item' && entry.label === label);
  assert.ok(item?.kind === 'item');
  item.onSelect?.();
};

const release = (changes: Partial<UpdateRelease>): UpdateRelease => ({
  stage: 'ready',
  version: '1.3.0',
  notes: 'Fixes the filter.',
  hasInstaller: true,
  progress: -1,
  fileName: '',
  site: 'example.com',
  fileManager: 'Finder',
  ...changes,
});

// The screen at a stage, and what its button did when pressed
const screenAt = (changes: Partial<UpdateRelease>) => {
  const { updates, calls } = backendWith({ notice: 'v1.3.0 available', checking: true });
  const screen = releaseScreen(release(changes), updates);
  screen.action?.onSelect();
  return { ...screen, button: screen.action?.label, did: calls };
};

test('the menu has the notice only while there is an update, and always the switch', () => {
  const upToDate = updateMenuItems(backendWith({ notice: '', checking: true }).updates, () => {});
  assert.deepEqual(labels(upToDate), ['-', 'Check for updates']);

  const withUpdate = updateMenuItems(backendWith({ notice: 'v1.3.0 available', checking: true }).updates, () => {});
  assert.deepEqual(labels(withUpdate), ['-', 'v1.3.0 available', 'Check for updates']);
});

test('the switch is ticked while checking, and choosing it turns checking the other way', () => {
  for (const checking of [true, false]) {
    const { updates, calls } = backendWith({ notice: '', checking });
    const items = updateMenuItems(updates, () => {});
    const switchItem = items.at(-1);

    assert.ok(switchItem?.kind === 'item');
    assert.equal(switchItem.ticked, checking);

    select(items, 'Check for updates');
    assert.deepEqual(calls, [`setChecking ${!checking}`]);
  }
});

test('choosing the notice shows the update, and opens no page', () => {
  const { updates, calls } = backendWith({ notice: 'v1.3.0 available', checking: true });
  let shown = 0;

  select(updateMenuItems(updates, () => void shown++), 'v1.3.0 available');

  assert.equal(shown, 1);
  assert.deepEqual(calls, []);
});

test('the update is shown once the plugin has asked, and only if there is one', async () => {
  const withUpdate = backendWith({ notice: 'v1.3.0 available', checking: true, release: release({ stage: 'asking' }) });
  assert.equal(await openRelease(withUpdate.updates), true);
  assert.deepEqual(withUpdate.calls, ['showRelease']);

  assert.equal(await openRelease(backendWith({ notice: '', checking: true }).updates), false);
});

test('a plugin that doesn\'t check adds nothing to the menu', () => {
  assert.deepEqual(updateMenuItems(undefined, () => {}), []);
});

test('an update with an installer offers to download it', () => {
  const screen = screenAt({ stage: 'ready', hasInstaller: true });

  assert.equal(screen.button, 'Download');
  assert.deepEqual(screen.did, ['download']);
  assert.equal(screen.progress, null);
});

test('an update with no installer to hand out offers the plugin\'s page, by its site', () => {
  const screen = screenAt({ stage: 'ready', hasInstaller: false });

  assert.equal(screen.button, 'Get it from example.com');
  assert.deepEqual(screen.did, ['openPage']);
});

test('a download shows how far it is, once its size is known, and can be cancelled', () => {
  const screen = screenAt({ stage: 'downloading', progress: 0.416 });

  assert.equal(screen.status, 'Downloading 42%');
  assert.equal(screen.progress, 0.416);
  assert.equal(screen.button, 'Cancel');
  assert.deepEqual(screen.did, ['cancelDownload']);

  assert.equal(screenAt({ stage: 'downloading', progress: -1 }).status, 'Downloading');
});

test('a saved installer is named and can be shown in the file manager', () => {
  const screen = screenAt({ stage: 'saved', fileName: 'Example-Plugin-1.3.0-macOS.dmg', fileManager: 'Explorer' });

  assert.match(screen.status, /Example-Plugin-1\.3\.0-macOS\.dmg/);
  assert.equal(screen.button, 'Show in Explorer');
  assert.deepEqual(screen.did, ['showDownloaded']);
  assert.equal(screen.progress, null);
});

test('a download that didn\'t work says so and offers the plugin\'s page', () => {
  const screen = screenAt({ stage: 'failed' });

  assert.match(screen.status, /did not work/);
  assert.equal(screen.button, 'Get it from example.com');
  assert.deepEqual(screen.did, ['openPage']);
});
