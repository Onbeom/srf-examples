export type SwarmHost = SrfViz.Host & { sendString(topic: string, text: string, options?: { moves?: boolean }): void };
