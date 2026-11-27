import type { AuthTokenDto, SessionDto } from "@/lib/dto";
import { ApiError } from "@/lib/entities";
import { toSessionDto } from "@/lib/mappers";
import {
  forwardToBackend,
  type BackendRequest,
  type HttpMethod,
} from "@/lib/server/backend-proxy";
import {
  clearSessionCookie,
  getSessionToken,
  setSessionCookie,
} from "@/lib/server/session";

interface CatchAllContext {
  params: Promise<{ path: string[] }>;
}

function problemResponse(error: ApiError): Response {
  const problem = {
    type: "about:blank",
    title: error.title,
    status: error.status,
    detail: error.detail,
    code: error.code,
    ...(error.errors ? { errors: error.errors } : {}),
  };
  return new Response(JSON.stringify(problem), {
    status: error.status,
    headers: { "Content-Type": "application/problem+json" },
  });
}

async function handle(
  request: Request,
  context: CatchAllContext,
  method: HttpMethod,
): Promise<Response> {
  try {
    const { path: segments } = await context.params;
    const path = segments.join("/");
    const search = new URL(request.url).search;
    const rawBody = method === "GET" || method === "DELETE" ? "" : await request.text();
    const token = await getSessionToken();

    const backendRequest: BackendRequest = {
      method,
      path,
      search,
      body: rawBody || undefined,
      authorization: token ? `Bearer ${token}` : undefined,
    };

    if (path === "auth/logout" && method === "POST") {
      await clearSessionCookie();
      return new Response(null, { status: 204 });
    }

    const isAuthWithToken =
      method === "POST" && (path === "auth/login" || path === "auth/register");

    const backendResponse = await forwardToBackend(backendRequest);

    if (!isAuthWithToken || !backendResponse.ok) {
      return backendResponse;
    }

    let authToken: AuthTokenDto;
    try {
      authToken = (await backendResponse.json()) as AuthTokenDto;
    } catch {
      throw new ApiError({
        status: 502,
        code: "INVALID_AUTH_RESPONSE",
        title: "Invalid auth response",
        detail: "The backend returned a response that could not be read.",
      });
    }

    if (typeof authToken.accessToken !== "string" || typeof authToken.expiresIn !== "number") {
      throw new ApiError({
        status: 502,
        code: "INVALID_AUTH_RESPONSE",
        title: "Invalid auth response",
        detail: "The backend did not return a valid token.",
      });
    }

    await setSessionCookie(authToken.accessToken, authToken.expiresIn);
    const session: SessionDto = toSessionDto(authToken);
    return Response.json(session, { status: backendResponse.status });
  } catch (error) {
    if (error instanceof ApiError) {
      return problemResponse(error);
    }
    return problemResponse(
      new ApiError({
        status: 502,
        code: "BACKEND_UNAVAILABLE",
        title: "Backend unavailable",
        detail: "The request could not be completed.",
      }),
    );
  }
}

export function GET(request: Request, context: CatchAllContext) {
  return handle(request, context, "GET");
}

export function POST(request: Request, context: CatchAllContext) {
  return handle(request, context, "POST");
}

export function PUT(request: Request, context: CatchAllContext) {
  return handle(request, context, "PUT");
}

export function PATCH(request: Request, context: CatchAllContext) {
  return handle(request, context, "PATCH");
}

export function DELETE(request: Request, context: CatchAllContext) {
  return handle(request, context, "DELETE");
}
