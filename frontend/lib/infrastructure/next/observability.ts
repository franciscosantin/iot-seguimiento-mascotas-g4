/** Server-only, redacted logging for the Next.js BFF. Never import from client code. */

export type LogSink = (line: string) => void;

type LogLevel = "warn" | "error";

export interface BffLogEvent {
  level: LogLevel;
  requestId: string;
  method: string;
  route: string;
  status: number;
  code?: string;
  upstreamStatus?: number;
}

export interface ServerErrorEvent {
  requestId: string;
  method: string;
  route: string;
  routeType: string;
  errorName: string;
  digest?: string;
}

const REQUEST_ID_HEADER = "x-request-id";
const REQUEST_ID_PATTERN = /^[A-Za-z0-9._-]{1,64}$/;
const ROUTE_LABELS = new Set([
  "auth",
  "pets",
  "devices",
  "capabilities",
  "embed-token",
  "pairing-codes",
]);

const defaultSink: LogSink = (line) => {
  console.log(line);
};

function write(record: Record<string, unknown>, sink: LogSink): void {
  sink(JSON.stringify({ ts: new Date().toISOString(), ...record }));
}

/** Accepts a valid incoming id, otherwise creates one. Values are never logged verbatim without validation. */
export function resolveRequestId(
  value: string | string[] | null | undefined,
): string {
  const candidate = Array.isArray(value) ? value[0] : value;
  return candidate && REQUEST_ID_PATTERN.test(candidate)
    ? candidate
    : globalThis.crypto.randomUUID();
}

/** Static route prefix only: raw segments carry pet ids and commands. */
export function routeLabel(segments: string[]): string {
  const first = segments[0] ?? "";
  return ROUTE_LABELS.has(first) ? first : "other";
}

export function logBffEvent(event: BffLogEvent, sink: LogSink = defaultSink): void {
  write(
    {
      service: "bff",
      level: event.level,
      requestId: event.requestId,
      method: event.method,
      route: event.route,
      status: event.status,
      ...(event.code ? { code: event.code } : {}),
      ...(event.upstreamStatus === undefined ? {} : { upstreamStatus: event.upstreamStatus }),
    },
    sink,
  );
}

export function logServerError(
  event: ServerErrorEvent,
  sink: LogSink = defaultSink,
): void {
  write(
    {
      service: "next",
      level: "error",
      requestId: event.requestId,
      method: event.method,
      route: event.route,
      routeType: event.routeType,
      errorName: event.errorName,
      ...(event.digest ? { digest: event.digest } : {}),
    },
    sink,
  );
}

/** Echoes the correlation id without rebuilding or consuming the response body. */
export function withRequestId(response: Response, requestId: string): Response {
  const headers = new Headers(response.headers);
  headers.set(REQUEST_ID_HEADER, requestId);
  return new Response(response.body, {
    status: response.status,
    statusText: response.statusText,
    headers,
  });
}
