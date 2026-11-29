export type HttpMethod = "GET" | "POST" | "PUT" | "PATCH" | "DELETE";

export interface BackendRequest {
  method: HttpMethod;
  path: string;
  search: string;
  body?: string;
  authorization?: string;
}

/** Server-only bridge to the NestJS backend. Never called from browser code. */
export async function forwardToBackend(request: BackendRequest): Promise<Response> {
  const baseUrl = process.env.NEXT_PUBLIC_API_URL || process.env.BACKEND_URL;
  if (!baseUrl) {
    throw new Error("NEXT_PUBLIC_API_URL (or BACKEND_URL) is not configured");
  }

  const normalizedPath = request.path.replace(/^\/+/, "");
  const url = `${baseUrl.replace(/\/+$/, "")}/${normalizedPath}${request.search}`;

  const headers: Record<string, string> = {};
  if (request.body !== undefined) {
    headers["Content-Type"] = "application/json";
  }
  if (request.authorization) {
    headers["Authorization"] = request.authorization;
  }

  return fetch(url, {
    method: request.method,
    headers,
    body: request.body,
    cache: "no-store",
  });
}
