/**
 * Native integrated-server Character Creator HTTP smoke check.
 *
 * Why this exists:
 * - Exercise the real server binary and the in-process HTTP listener.
 * - Verify persisted `CC Status` state is loaded into the live runtime gate
 *   on server startup.
 * - Confirm account-file materialization uses the server runtime writable root.
 */

import fs from "node:fs";
import os from "node:os";
import path from "node:path";

import {
  assertFileExists,
  reserveLocalPortReservation,
  sleepMs,
  spawnWithLog,
  terminateProcessBestEffort,
  withDarwinFrameworkLibraryPath,
} from "./lib/command";

function usage(): never {
  console.error(
    "usage: bun run tools/ci/ts/character_creation_http_integration_check.ts <server-binary> [server-working-dir]",
  );
  process.exit(2);
}

function assertJsonAccountFile(accountPath: string, expectedAccountName: string): void {
  const fileText = fs.readFileSync(accountPath, "utf8");
  if (fileText.includes("secret-pass")) {
    throw new Error(`expected account file to avoid plaintext password storage: ${accountPath}`);
  }

  let parsed: Record<string, unknown>;
  try {
    parsed = JSON.parse(fileText) as Record<string, unknown>;
  } catch (error) {
    const message = error instanceof Error ? error.message : String(error);
    throw new Error(`expected JSON account file at ${accountPath}, parse failed: ${message}`);
  }

  const schemaVersion = parsed.schemaVersion;
  if (schemaVersion !== 2) {
    throw new Error(`expected schemaVersion=2 in ${accountPath}, received ${String(schemaVersion)}`);
  }

  const accountNode = typeof parsed.account === "object" && parsed.account !== null
    ? parsed.account as Record<string, unknown>
    : null;
  const identityNode = typeof parsed.identity === "object" && parsed.identity !== null
    ? parsed.identity as Record<string, unknown>
    : null;
  const authNode = typeof parsed.auth === "object" && parsed.auth !== null
    ? parsed.auth as Record<string, unknown>
    : null;
  const passwordNode = authNode && typeof authNode.password === "object" && authNode.password !== null
    ? authNode.password as Record<string, unknown>
    : null;

  if (accountNode?.userName !== expectedAccountName) {
    throw new Error(`expected account.userName=${expectedAccountName} in ${accountPath}`);
  }
  if (accountNode?.email !== `${expectedAccountName}@example.com`) {
    throw new Error(`expected persisted email for ${expectedAccountName} in ${accountPath}`);
  }
  if (identityNode?.playerName !== expectedAccountName) {
    throw new Error(`expected identity.playerName=${expectedAccountName} in ${accountPath}`);
  }
  if (typeof passwordNode?.phc !== "string" || !(passwordNode.phc as string).startsWith("$argon2id$")) {
    throw new Error(`expected Argon2id PHC password hash in ${accountPath}`);
  }
}

function buildCreatePayload(characterName: string): string {
  return JSON.stringify({
    characterName,
    characterSex: "Male",
    password: "secret-pass",
    email: `${characterName}@example.com`,
    characterClass: "Fighter",
    skillSheet: {
      Anatomy: 2,
      Blacksmithing: 1,
      Cooking: 1,
      "Detecting Hidden": 1,
      Fishing: 1,
      Healing: 1,
      Hiding: 1,
      Lockpicking: 1,
      Lumberjacking: 1,
      Melee: 4,
      Mining: 1,
      Parrying: 4,
      "Resisting Magic": 1,
      "Special/Fighter": 4,
      Tailoring: 1,
      Tinkering: 1,
      Woodworking: 1,
      Wrestling: 1,
    },
  });
}

const HttpAttemptTimeoutMs = 1000;

async function fetchResponseWithTimeout(url: string, init?: RequestInit): Promise<Response> {
  const controller = new AbortController();
  const timeout = setTimeout(() => {
    controller.abort();
  }, HttpAttemptTimeoutMs);

  try {
    return await fetch(url, {
      ...init,
      signal: controller.signal,
    });
  } finally {
    clearTimeout(timeout);
  }
}

async function fetchTextWithTimeout(url: string): Promise<string> {
  const response = await fetchResponseWithTimeout(url);
  return await response.text();
}

function formatHttpWaitFailure(
  url: string,
  lastBody: string | null,
  lastError: string | null,
  debugDetails: string,
): Error {
  const parts = [`Timed out waiting for expected response: ${url}`];
  if (lastBody !== null) {
    parts.push(`last_response_body=${lastBody}`);
  }
  if (lastError !== null) {
    parts.push(`last_fetch_error=${lastError}`);
  }
  if (debugDetails.length > 0) {
    parts.push(debugDetails);
  }
  return new Error(parts.join("\n"));
}

async function waitForHttpBody(
  url: string,
  predicate: (body: string) => boolean,
  getDebugDetails: () => string,
): Promise<string> {
  let lastBody: string | null = null;
  let lastError: string | null = null;
  for (let attempt = 0; attempt < 60; attempt += 1) {
    try {
      const body = await fetchTextWithTimeout(url);
      lastBody = body;
      lastError = null;
      if (predicate(body)) {
        return body;
      }
    } catch (error) {
      lastError = error instanceof Error ? error.message : String(error);
      // Server may still be booting.
    }
    await sleepMs(250);
  }

  throw formatHttpWaitFailure(url, lastBody, lastError, getDebugDetails());
}

function extractCharacterCreationPort(logText: string): number | null {
  const match = /\[CharacterCreationService\] Listening on 127\.0\.0\.1:(\d+)\b/.exec(logText);
  if (!match) {
    return null;
  }

  const parsed = Number(match[1]);
  return Number.isInteger(parsed) && parsed > 0 ? parsed : null;
}

function isCharacterCreationBindConflict(logText: string): boolean {
  return logText.includes("[CharacterCreationService] Unable to bind to ") || logText.includes("Unable to listen on port");
}

// HTTP starts before the map and halls load. A healthy HTTP response alone
// can hide a server which never reaches the gameplay listener.
async function waitForServer(logPath: string, getExitCode: () => number | null): Promise<number> {
  for (let attempt = 0; attempt < 120; attempt += 1) {
    const logText = fs.existsSync(logPath) ? fs.readFileSync(logPath, "utf8") : "";
    if (getExitCode() !== null) {
      throw new Error(`Server exited before HTTP and gameplay were ready\n${logText}`);
    }
    const port = extractCharacterCreationPort(logText);
    if (port !== null && logText.includes("Network initialization complete after")) {
      return port;
    }
    await sleepMs(250);
  }

  const logText = fs.existsSync(logPath) ? fs.readFileSync(logPath, "utf8") : "";
  throw new Error(`Server did not start both HTTP and gameplay on loopback\n${logText}`);
}

function linuxModuleEnvironment(serverBinary: string): Record<string, string> {
  if (process.platform !== "linux") return {};
  const binaryDir = path.dirname(serverBinary);
  const variant = path.basename(binaryDir).toLowerCase() === "release" ? "Release" : "Debug";
  const candidates = [
    process.env.OPENPLAY_LIB,
    path.join(binaryDir, "OpenPlay Modules"),
    path.resolve(binaryDir, "../..", `external/OpenPlay_${variant}/src/OpenPlay_${variant}-build`),
  ];
  const moduleDir = candidates.find((dir) => dir && fs.existsSync(path.join(dir, "libtcpip.so")));
  if (!moduleDir) throw new Error("Linux OpenPlay module not found; set OPENPLAY_LIB to the directory containing libtcpip.so.");
  return {
    SDL_VIDEODRIVER: process.env.SDL_VIDEODRIVER ?? "dummy",
    SDL_AUDIODRIVER: process.env.SDL_AUDIODRIVER ?? "dummy",
    OPENPLAY_LIB: moduleDir,
    LD_LIBRARY_PATH: [binaryDir, moduleDir, process.env.LD_LIBRARY_PATH].filter(Boolean).join(":"),
  };
}

async function startServer(
  serverBinary: string,
  serverWorkingDir: string,
  runtimeServerRoot: string,
  logPath: string,
): Promise<{ server: ReturnType<typeof spawnWithLog>; port: number }> {
  const indexPath = path.join(runtimeServerRoot, "Oberin Halls", "Halls Locations");
  const seed = fs.readFileSync(new URL("../../../serversettings/Oberin Halls/Halls Locations", import.meta.url));
  // A prior Windows shutdown writes this text file with CRLF. Accept that
  // complete representation, then require startup to preserve it byte for byte.
  const before = fs.existsSync(indexPath) ? fs.readFileSync(indexPath) : seed;
  if (!before.equals(seed) && !before.equals(Buffer.from(seed.toString("ascii").replaceAll("\n", "\r\n")))) {
    throw new Error("The saved guild hall index differs from the historical seed");
  }
  for (let attempt = 0; attempt < 5; attempt += 1) {
    fs.writeFileSync(logPath, "", "utf8");
    const portReservation = await reserveLocalPortReservation("127.0.0.1");
    const requestedPort = portReservation.port;
    const gameplay = await reserveLocalPortReservation("127.0.0.1");
    await Promise.all([portReservation.release(), gameplay.release()]);
    const server = spawnWithLog(serverBinary, [], logPath, {
      cwd: serverWorkingDir,
      env: withDarwinFrameworkLibraryPath({
        ...process.env,
        ...linuxModuleEnvironment(serverBinary),
        // Do not inherit a live world's configuration or publish test services.
        OBERIN_SERVER_RUNTIME_CONFIG_PATH: "",
        OBERIN_RUNTIME_SERVER_SEED_ROOT: "",
        OBERIN_CHARACTER_CREATION_BIND_ADDRESS: "",
        OBERIN_OPENPLAY_LOOPBACK_ONLY: "1",
        OBERIN_SERVER_TCP_PORT: String(gameplay.port),
        OBERIN_CHARACTER_CREATION_PORT: String(requestedPort),
        OBERIN_RUNTIME_FORCE_ROLE: "server",
        OBERIN_RUNTIME_SERVER_ROOT: runtimeServerRoot,
      }, serverWorkingDir),
    });

    try {
      const port = await waitForServer(logPath, () => server.exitCode);
      if (!fs.readFileSync(indexPath).equals(before)) {
        throw new Error("The server changed the guild hall index during startup");
      }
      console.log("Gameplay listener ready and guild hall index unchanged");
      return { server, port };
    } catch (error) {
      const logText = fs.existsSync(logPath) ? fs.readFileSync(logPath, "utf8") : "";
      await terminateProcessBestEffort(server, "character-creation-http-server");
      if (attempt < 4 && isCharacterCreationBindConflict(logText)) {
        continue;
      }
      throw error;
    }
  }

  throw new Error("Character Creator native server failed to bind after repeated retries");
}

async function main(): Promise<void> {
  const args = process.argv.slice(2);
  if (args.length < 1 || args.length > 2) {
    usage();
  }

  const serverBinary = path.resolve(args[0]);
  assertFileExists(serverBinary, "server binary");

  const serverWorkingDir = path.resolve(args[1] ?? path.dirname(serverBinary));
  const tempDir = fs.mkdtempSync(path.join(os.tmpdir(), "oberin_character_creation_http."));
  const runtimeServerRoot = path.join(tempDir, "server-root");
  const accountName = "Testplayer";
  const accountPath = path.join(runtimeServerRoot, "Accounts", accountName);
  const ccStatusPath = path.join(runtimeServerRoot, "CC Status");
  const logPath = path.join(tempDir, "server.log");

  fs.mkdirSync(runtimeServerRoot, { recursive: true });

  let { server, port } = await startServer(serverBinary, serverWorkingDir, runtimeServerRoot, logPath);
  let succeeded = false;

  const stopServer = async () => {
    await terminateProcessBestEffort(server, "character-creation-http-server");
    if (process.platform !== "win32" && server.exitCode !== 0) {
      throw new Error(`Server failed to shut down cleanly (${server.signalCode ?? server.exitCode}), see ${logPath}`);
    }
  };

  const buildDebugDetails = (): string => {
    const logText = fs.existsSync(logPath) ? fs.readFileSync(logPath, "utf8") : "";
    return [
      `server_exit_code=${server.exitCode === null ? "running" : String(server.exitCode)}`,
      `server_log_path=${logPath}`,
      "server_log_begin",
      logText,
      "server_log_end",
      `runtime_server_root=${runtimeServerRoot}`,
      `cc_status_exists=${fs.existsSync(ccStatusPath) ? "true" : "false"}`,
      `account_exists=${fs.existsSync(accountPath) ? "true" : "false"}`,
    ].join("\n");
  };

  try {
    const initialUrl = `http://127.0.0.1:${port}`;

    const createUrl = `${initialUrl}/create`;
    const initialServerStatusBody = await waitForHttpBody(
      `${initialUrl}/status`,
      (body) => body.includes("\"status\":\"OK\"") && body.includes("\"playersOnline\":0"),
      buildDebugDetails,
    );
    if (!initialServerStatusBody.includes("\"characterCreatorOnline\":true")) {
      throw new Error(`Expected account creation on first launch, received: ${initialServerStatusBody}`);
    }

    await waitForHttpBody(
      `${initialUrl}/character-creator/status`,
      (body) => body.includes("\"status\":\"OK\""),
      buildDebugDetails,
    );
    const options = JSON.parse(await fetchTextWithTimeout(`${initialUrl}/character-creator/options`));
    if (options.status !== "OK" || options.skillPointBudget !== 10 || options.classes?.length !== 6) {
      throw new Error("Expected all six character classes and ten starting skill points");
    }

    const createResponse = await fetchResponseWithTimeout(createUrl, {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: buildCreatePayload(accountName),
    });
    const createBody = await createResponse.text();
    if (!createBody.includes("\"status\":\"OK\"")) {
      throw new Error(`Expected create success response, received: ${createBody}`);
    }

    if (!fs.existsSync(accountPath)) {
      throw new Error(`Expected account file at ${accountPath}`);
    }
    assertJsonAccountFile(accountPath, accountName);

    const duplicateResponse = await fetchResponseWithTimeout(createUrl, {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: buildCreatePayload(accountName),
    });
    const duplicateBody = await duplicateResponse.text();
    if (!duplicateBody.includes("Character name already exists.")) {
      throw new Error(`Expected duplicate-name rejection, received: ${duplicateBody}`);
    }

    await stopServer();
    if (fs.readFileSync(ccStatusPath, "utf8").trim() !== "On") {
      throw new Error("Expected first launch to persist CC Status");
    }
    // Removing the marker is the historical operator opt-out.
    fs.unlinkSync(ccStatusPath);
    ({ server, port } = await startServer(serverBinary, serverWorkingDir, runtimeServerRoot, logPath));
    const restartedUrl = `http://127.0.0.1:${port}`;
    const offlineStatus = JSON.parse(await fetchTextWithTimeout(`${restartedUrl}/status`));
    const offlineHealth = JSON.parse(await fetchTextWithTimeout(`${restartedUrl}/character-creator/status`));
    if (offlineStatus.characterCreatorOnline !== false || offlineHealth.status !== "Error" ||
        !offlineHealth.error?.includes("offline") || fs.existsSync(ccStatusPath)) {
      throw new Error("Disabled character creation did not survive restart");
    }
    assertJsonAccountFile(accountPath, accountName);
    console.log("New world enabled all six classes, created an account and rejected the duplicate.");
    console.log("Restart preserved the account and respected disabled character creation.");
    await stopServer();
    succeeded = true;
  } finally {
    if (!succeeded) {
      await terminateProcessBestEffort(server, "character-creation-http-server");
    }
    if (!succeeded || process.env.OBERIN_CHARACTER_CREATION_HTTP_KEEP_ARTIFACTS === "1") {
      console.error(`[character-creation-http] preserving artifacts at ${tempDir}`);
    } else {
      fs.rmSync(tempDir, { recursive: true, force: true });
    }
  }
}

main().catch((error: unknown) => {
  const message = error instanceof Error ? error.message : String(error);
  console.error(message);
  process.exit(1);
});
