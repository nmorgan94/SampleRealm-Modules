// Mirrors updates/UpdateActions.cpp
import type { UpdateBackend, UpdateRelease } from '../backend.ts';
import type { MenuItem } from './Menu.tsx';

// The notice when there is one, and the switch. Nothing in a plugin that doesn't check
export function updateMenuItems(updates: UpdateBackend | undefined, showRelease: () => void): MenuItem[] {
  if (!updates) return [];

  const { notice, checking } = updates.status();

  return [
    { kind: 'separator' },
    ...(notice ? [{ kind: 'item' as const, label: notice, onSelect: showRelease }] : []),
    { kind: 'item', label: 'Check for updates', ticked: checking, onSelect: () => updates.setChecking(!checking) },
  ];
}

// Whether there is an update for its screen to show
export async function openRelease(updates: UpdateBackend): Promise<boolean> {
  await updates.showRelease();
  return !!updates.status().release;
}

export interface ReleaseScreen {
  // Under the notes
  status: string;
  // 0 to 1, below 0 for a size not yet known, or null when nothing is downloading
  progress: number | null;
  // Beside Close. Null while there is nothing to do
  action: { label: string; onSelect(): void } | null;
}

// What the update's screen says and offers at each stage
export function releaseScreen(release: UpdateRelease, updates: UpdateBackend): ReleaseScreen {
  const fromThePage = { label: `Get it from ${release.site}`, onSelect: () => updates.openPage() };

  switch (release.stage) {
    case 'asking':
      return { status: '', progress: null, action: null };
    case 'ready':
      return { status: '', progress: null, action: release.hasInstaller ? { label: 'Download', onSelect: () => updates.download() } : fromThePage };
    case 'downloading':
      return {
        status: release.progress < 0 ? 'Downloading' : `Downloading ${Math.round(release.progress * 100)}%`,
        progress: release.progress,
        action: { label: 'Cancel', onSelect: () => updates.cancelDownload() },
      };
    case 'saved':
      return {
        status: `Saved in Downloads as ${release.fileName}. Close before installing.`,
        progress: null,
        action: { label: `Show in ${release.fileManager}`, onSelect: () => updates.showDownloaded() },
      };
    case 'failed':
      return { status: 'The download did not work.', progress: null, action: fromThePage };
  }
}
