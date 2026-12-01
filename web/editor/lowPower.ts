// Web only: the "Low power UI" switch. On, shaders hold one frame, drawn values jump and meters are drawn half as often
import { useSyncExternalStore } from 'react';
import { listenerSet } from '../backend.ts';
import { browserStorage, type KeyValueStorage } from '../browserStorage.ts';
import type { MenuItem } from './Menu.tsx';

const STORAGE_KEY = 'samplerealm-low-power-ui';

// Meter ticks between drawings while the switch is on
export const LOW_POWER_TICKS_PER_DRAW = 2;

// Storage that is blocked or full throws
function stored(storage: KeyValueStorage | undefined) {
  try {
    return storage?.getItem(STORAGE_KEY) === 'true';
  } catch {
    return false;
  }
}

// Off until switched on. Where storage refuses, it lasts as long as the page
export function lowPowerSetting(storage: KeyValueStorage | undefined) {
  const listeners = listenerSet<[]>();
  let on = stored(storage);

  return {
    on: () => on,
    set: (next: boolean) => {
      on = next;
      listeners.notify();

      try {
        storage?.setItem(STORAGE_KEY, String(next));
      } catch {
        // Not remembered
      }
    },
    subscribe: listeners.add,
  };
}

export type LowPowerSetting = ReturnType<typeof lowPowerSetting>;

export const lowPowerMenuItems = (setting: LowPowerSetting): MenuItem[] => [
  { kind: 'item', label: 'Low power UI', ticked: setting.on(), onSelect: () => setting.set(!setting.on()) },
];

let pageSetting: LowPowerSetting | undefined;

export const pageLowPower = () => (pageSetting ??= lowPowerSetting(browserStorage()));

export function useLowPowerUi() {
  const setting = pageLowPower();
  return useSyncExternalStore(setting.subscribe, setting.on);
}
