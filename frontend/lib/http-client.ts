import { toApiError } from "./mappers";

type HttpMethod = "GET" | "POST" | "PUT" | "PATCH" | "DELETE";

interface ApiRequest {
  method?: HttpMethod;
  body?: unknown;
  headers?: Record<string, string>;
}

const API_BASE_PATH = "/api/v1";

/** Browser-side client. Talks only to our same-origin BFF; the JWT stays in a cookie. */
export async function apiFetch<TDto>(path: string, request: ApiRequest = {}): Promise<TDto> {
  const url = `${API_BASE_PATH}${path.startsWith("/") ? path : `/${path}`}`;
  const headers: Record<string, string> = {
    "Content-Type": "application/json",
    ...request.headers,
  };

  const response = await fetch(url, {
    method: request.method ?? "GET",
    headers,
    body: request.body === undefined ? undefined : JSON.stringify(request.body),
    cache: "no-store",
  });

  if (response.status === 204) {
    return undefined as TDto;
  }

  const text = await response.text();
  let payload: unknown = null;
  if (text) {
    try {
      payload = JSON.parse(text);
    } catch {
      payload = null;
    }
  }

  if (!response.ok) {
    throw toApiError(payload, response.status);
  }

  return payload as TDto;
}
