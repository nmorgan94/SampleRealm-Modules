// The page's own storage, for what the editor and the demo remember
export type KeyValueStorage = Pick<Storage, 'getItem' | 'setItem'>;

// Undefined where it's blocked, which throws on access, and under Node
export function browserStorage(): KeyValueStorage | undefined {
  try {
    return window.localStorage;
  } catch {
    return undefined;
  }
}
