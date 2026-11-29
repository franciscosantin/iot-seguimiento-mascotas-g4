import type { Instrumentation } from "next";
import { logServerError, resolveRequestId } from "@/lib/infrastructure/next/observability";

/**
 * Errors that escape a Route Handler or a render never reach the BFF's catch.
 * Only allowlisted fields are logged: request.path and request.headers are
 * intentionally omitted because they can carry query values and credentials.
 */
export const onRequestError: Instrumentation.onRequestError = (
  error,
  request,
  context,
) => {
  const digest =
    typeof error === "object" && error !== null && "digest" in error
      ? String(error.digest)
      : undefined;

  logServerError({
    requestId: resolveRequestId(
      request.headers["x-request-id"] ?? request.headers["X-Request-Id"],
    ),
    method: request.method,
    route: context.routePath,
    routeType: context.routeType,
    errorName: error instanceof Error ? error.name : "UnknownError",
    digest,
  });
};
