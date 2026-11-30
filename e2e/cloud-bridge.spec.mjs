import { expect, test } from "@playwright/test";
import { loadEvidence } from "./evidence.mjs";

const evidence = loadEvidence();
const runId = Date.now();
const email = `e2e-${runId}@example.com`;
const petName = `Luna E2E ${runId}`;
const password = "secreto123";

test("native evidence drives the map, live status and find-me ACK in HTTP mode", async ({
  page,
}) => {
  const browserRequests = [];
  page.on("request", (request) => browserRequests.push(request.url()));

  await page.goto("/register");
  await page.getByLabel("Nombre").fill("E2E Ana");
  await page.getByLabel("Correo electrónico").fill(email);
  await page.getByLabel("Contraseña", { exact: true }).fill(password);
  await page.getByLabel("Repetir contraseña").fill(password);
  await page.getByRole("button", { name: "Crear cuenta" }).click();
  await expect(page).toHaveURL(/\/dashboard\/?$/);

  const session = (await page.context().cookies()).find(
    (cookie) => cookie.name === "iot-seguimiento-mascotas.session",
  );
  expect(session).toBeDefined();
  expect(session.httpOnly).toBe(true);

  const petResponse = await page.request.post("/api/v1/pets", {
    data: { name: petName, species: "dog" },
  });
  expect(petResponse.status()).toBe(201);
  const pet = await petResponse.json();

  await page.goto(`/dashboard/pets/${pet.id}`);
  await page.getByRole("button", { name: "Generar código" }).click();
  await expect(page.getByRole("button", { name: "Vincular" })).toBeVisible();
  await page.getByRole("button", { name: "Vincular" }).click();
  await expect(page.getByText("Esta mascota tiene un collar vinculado.")).toBeVisible();

  await page.getByRole("link", { name: "Mapa", exact: true }).click();
  await expect(page.getByRole("heading", { name: "Mapa en vivo" })).toBeVisible();
  await page.getByRole("button", { name: petName, exact: true }).click();
  await expect(
    page.locator(`.leaflet-marker-icon[title="${evidence.deviceName}"]`),
  ).toHaveCount(1);
  await expect(page.locator(".ob-badge-online")).toContainText("En línea");
  await expect(page.locator(".ob-battery")).toContainText(
    String(evidence.batteryPct),
  );
  await expect(
    page.getByText(/Último reporte:.*ART \(GMT-3\)/),
  ).toBeVisible();

  await page.getByRole("link", { name: "Mis mascotas" }).click();
  await page.getByRole("link", { name: "Mapa" }).click();
  await expect(
    page.getByText(/Último reporte:.*ART \(GMT-3\)/),
  ).toBeVisible();

  await page.goto(`/dashboard/pets/${pet.id}`);
  await expect(page.getByRole("heading", { name: "Buscar mascota" })).toBeVisible();
  await page.getByRole("button", { name: "Enviar comando" }).click();
  await expect(
    page.getByText("Comando enviado. Esperando confirmación del collar…"),
  ).toBeVisible();

  const ackResponse = await page.request.post(
    `http://127.0.0.1:4101/__test/commands/${evidence.commandId}/ack`,
  );
  expect(ackResponse.status()).toBe(200);
  expect(await ackResponse.json()).toMatchObject({
    commandId: evidence.commandId,
    status: "acked",
    source: evidence.scenario,
    atMs: evidence.ackAtMs,
  });
  await expect(page.getByText("El collar confirmó el comando.")).toBeVisible();

  expect(
    browserRequests.some((url) => url.includes("127.0.0.1:3101")),
  ).toBe(false);
});
