import { toApiError } from "./mappers";
import { getAccessToken } from "./token-storage";

type HttpMethod = "GET" | "POST" | "PUT" | "PATCH" | "DELETE";

interface ApiRequest {
  method?: HttpMethod;
  body?: unknown;
  headers?: Record<string, string>;
}

/** Performs a request to /api/v1 and returns the raw DTO. Only repositories call this. */
export async function apiFetch<TDto>(path: string, request: ApiRequest = {}): Promise<TDto> {
  const baseUrl = process.env.NEXT_PUBLIC_API_URL;
  if (!baseUrl) {
    throw new Error("NEXT_PUBLIC_API_URL is not configured");
  }

  const url = `${baseUrl.replace(/\/+$/, "")}${path.startsWith("/") ? path : `/${path}`}`;
  const token = getAccessToken();
  const headers: Record<string, string> = {
    "Content-Type": "application/json",
    ...(token ? { Authorization: `Bearer ${token}` } : {}),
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
