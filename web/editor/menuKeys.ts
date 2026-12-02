import type { MenuItem } from './Menu.tsx';

// A row the keys can land on: not a header, a separator or a disabled item
export const isChoice = (item: MenuItem | undefined) => item?.kind === 'submenu' || (item?.kind === 'item' && !item.disabled);

const MENU_KEYS = new Set(['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Home', 'End', 'PageUp', 'PageDown', 'Enter', ' ']);

// Keys an open menu keeps from the control it opened from, whether or not it acts on them
export const isMenuKey = (key: string) => MENU_KEYS.has(key);

// How far a list is scrolled once a row is in view, moved no further than it needs
export const scrollTopShowing = (rowTop: number, rowHeight: number, scrollTop: number, viewHeight: number) =>
  Math.min(rowTop, Math.max(scrollTop, rowTop + rowHeight - viewHeight));

// The next such row up or down from one, or from outside the menu, going round at its ends. Null in a menu with none
export function nextChoice(items: MenuItem[], from: number | null, step: 1 | -1) {
  const start = from ?? (step > 0 ? -1 : items.length);

  for (let moved = 1; moved <= items.length; moved++) {
    const index = (((start + step * moved) % items.length) + items.length) % items.length;
    if (isChoice(items[index])) return index;
  }

  return null;
}
