import { z } from "zod";
import { AppError } from "@/lib/domain/entities";
import { toAppError } from "./mappers";

type HttpMethod = "GET" | "POST" | "PUT" | "PATCH" | "DELETE";

interface ApiRequest {
  method?: HttpMethod;
  body?: unknown;
  headers?: Record<string, string>;
}

const API_BASE_PATH = "/api/v1";

function parseResponse<TSchema extends z.ZodType>(
  schema: TSchema,
  payload: unknown,
): z.infer<TSchema> {
  const result = schema.safeParse(payload);
  if (!result.success) throw new AppError("invalid-response");
  return result.data;
}

/** Browser-side client. Talks only to our same-origin BFF; the JWT stays in a cookie. */
export async function apiFetch<TSchema extends z.ZodType>(
  path: string,
  schema: TSchema,
  request: ApiRequest = {},
): Promise<z.infer<TSchema>> {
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
    return parseResponse(schema, undefined);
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
    throw toAppError(payload, response.status);
  }

  return parseResponse(schema, payload);
}
