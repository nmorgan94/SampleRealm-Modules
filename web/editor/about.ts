// The About message. `running` is editor/About.cpp's, or the demo's own
import type { UiInfo } from '../backend.ts';

export type About = Pick<UiInfo, 'version' | 'commit' | 'build'>;

export const aboutText = ({ version, build, commit }: About, running: string) =>
  [`Version ${version}`, `${build} build`, `Commit ${commit}`, running].join('\n');
