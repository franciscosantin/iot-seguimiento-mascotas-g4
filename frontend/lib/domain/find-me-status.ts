import { AppError, type CommandStatus } from "./entities";

const TRANSIENT_KINDS = new Set<AppError["kind"]>(["rate-limited", "upstream-unavailable"]);

export function isTransientFindMeError(error: unknown): boolean {
  return error instanceof AppError && TRANSIENT_KINDS.has(error.kind);
}

export function findMeRetryDelay(failureCount: number): number {
  return Math.min(1000 * 2 ** failureCount, 8000);
}

/** Polling continues only while the command is pending and before its deadline. */
export function shouldKeepPolling(status: CommandStatus | undefined, now = Date.now()): boolean {
  if (!status || status.status !== "pending") return false;
  if (status.expiresAt && now >= status.expiresAt.getTime()) return false;
  return true;
}
