import type { Cloud } from './cloud.ts';
import type { Image } from './PhoneCamera.ts';

export const COLOR = 'color_image/compressed', POINTS = 'pointcloud';

export type PhoneHost = {
  subscribe(name: typeof COLOR, callback: (image: Image) => void): () => void;
  subscribe(name: typeof POINTS, callback: (cloud: Cloud) => void, options: SrfViz.TopicOptions): () => void;
  latest(name: typeof POINTS): Cloud | undefined;
  topicInfo(name: string): { muted?: string[] } | undefined;
} & SrfViz.Host;
