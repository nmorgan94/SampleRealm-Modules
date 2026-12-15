// The update's own screen, over the editor: what it holds, and its installer saved for the user
import { useEffect, useState } from 'react';
import type { UpdateBackend } from '../backend.ts';
import { TextButton } from './controls.tsx';
import { juceHeight } from './fonts.ts';
import { Modal } from './Modal.tsx';
import { releaseScreen } from './updateActions.ts';

const EDGE = { x: 20, y: 16 };
const BUTTON = { width: 90, height: 28 };
const ACTION_WIDTH = 190;
const TEXT_FONT = 12;
const STATUS = { height: 30, gap: 10 };
const BAR_HEIGHT = 3;
// As tall as what it holds, up to maxHeight, where the notes scroll
const PANEL = {
  display: 'flex',
  flexDirection: 'column',
  width: 440,
  maxWidth: '100%',
  maxHeight: 'min(300px, 100%)',
  padding: `48px ${EDGE.x}px ${EDGE.y + BUTTON.height + STATUS.gap}px`,
} as const;

export function UpdateOverlay({ updates, installed, close }: { updates: UpdateBackend; installed: string; close(): void }) {
  const [release, setRelease] = useState(() => updates.status().release);

  useEffect(() => {
    setRelease(updates.status().release);
    return updates.onStatus((status) => setRelease(status.release));
  }, [updates]);

  if (!release) return null;

  const { status, progress, action } = releaseScreen(release, updates);
  const undecided = release.stage === 'ready' || release.stage === 'failed';
  const text = { fontSize: juceHeight(TEXT_FONT), lineHeight: `${TEXT_FONT + 3}px` };

  return (
    <Modal label={`Version ${installed} → ${release.version}`} titleInset={EDGE} panel={PANEL} onClose={close}>
      {release.notes && (
        <div
          className="min-h-0 overflow-y-auto whitespace-pre-wrap [scrollbar-color:var(--color-scrollbar)_transparent] [scrollbar-width:thin]"
          style={{ marginBottom: STATUS.gap, ...text }}
        >
          {release.notes}
        </div>
      )}
      <div
        className="relative shrink-0 overflow-hidden"
        style={{ height: STATUS.height, ...text }}
        aria-live="polite"
      >
        {status}
        {progress !== null && (
          <div className="absolute inset-x-0 bottom-0 overflow-hidden rounded-full bg-widget" style={{ height: BAR_HEIGHT }}>
            <div
              className="h-full origin-left bg-title"
              style={progress < 0 ? { opacity: 0.4 } : { transform: `scaleX(${progress})` }}
            />
          </div>
        )}
      </div>
      <TextButton
        text={undecided ? 'Later' : 'Close'}
        style={{ right: EDGE.x + (action ? ACTION_WIDTH + 8 : 0), bottom: EDGE.y, ...BUTTON }}
        onClick={close}
      />
      {action && <TextButton text={action.label} style={{ right: EDGE.x, bottom: EDGE.y, ...BUTTON, width: ACTION_WIDTH }} onClick={action.onSelect} />}
    </Modal>
  );
}
