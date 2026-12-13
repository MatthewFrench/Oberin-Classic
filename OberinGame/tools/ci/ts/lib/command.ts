/** Process, port and library helpers for the native account-service check. */
import { ChildProcess, SpawnOptions, spawn, spawnSync } from "node:child_process";
import fs from "node:fs";
import net from "node:net";
import path from "node:path";

const SIGNAL_ZERO = 0 as NodeJS.Signals | number;

export function assertFileExists(targetPath: string, label: string): void {
  if (!fs.existsSync(targetPath) || !fs.statSync(targetPath).isFile()) {
    throw new Error(`missing ${label}: ${targetPath}`);
  }
}

export function spawnWithLog(
  commandName: string,
  args: string[],
  logPath: string,
  options: SpawnOptions = {},
): ChildProcess {
  const outFd = fs.openSync(logPath, "a");

  const child = spawn(commandName, args, {
    ...options,
    stdio: ["ignore", outFd, outFd],
  });

  child.once("exit", () => {
    try {
      fs.closeSync(outFd);
    } catch {
      // Descriptor already closed.
    }
  });

  return child;
}

export interface LocalPortReservation {
  readonly host: string;
  readonly port: number;
  release(): Promise<void>;
}

class ServerPortReservation implements LocalPortReservation {
  public readonly host: string;
  public readonly port: number;
  private readonly server: net.Server;
  private released = false;

  public constructor(server: net.Server, host: string, port: number) {
    this.server = server;
    this.host = host;
    this.port = port;
  }

  public async release(): Promise<void> {
    if (this.released) {
      return;
    }
    this.released = true;

    await new Promise<void>((resolve, reject) => {
      this.server.close((error) => {
        if (error) {
          reject(error);
          return;
        }
        resolve();
      });
    });
  }
}

export async function reserveLocalPortReservation(host = "127.0.0.1"): Promise<LocalPortReservation> {
  return await new Promise<LocalPortReservation>((resolve, reject) => {
    const server = net.createServer();
    server.unref();
    server.on("error", reject);
    server.listen(0, host, () => {
      const address = server.address();
      if (!address || typeof address === "string") {
        server.close(() => reject(new Error("failed to reserve local TCP port")));
        return;
      }

      resolve(new ServerPortReservation(server, host, address.port));
    });
  });
}

export function sleepMs(ms: number): Promise<void> {
  return new Promise((resolve) => {
    setTimeout(resolve, ms);
  });
}

function processIsAlive(pid?: number): boolean {
  if (!pid) {
    return false;
  }

  try {
    process.kill(pid, SIGNAL_ZERO);
    return true;
  } catch {
    return false;
  }
}

function processGroupIsAlive(pgid?: number): boolean {
  if (!pgid || process.platform === "win32") {
    return false;
  }

  try {
    process.kill(-pgid, SIGNAL_ZERO);
    return true;
  } catch {
    return false;
  }
}

function describeShutdownTarget(pid: number): string {
  if (process.platform === "win32") {
    return `pid=${pid}`;
  }
  return `pid=${pid} pgid=${pid}`;
}

function signalWindowsProcessTree(pid: number, force: boolean): void {
  const args = ["/PID", String(pid), "/T"];
  if (force) {
    args.push("/F");
  }

  try {
    const result = spawnSync("taskkill", args, {
      stdio: "ignore",
      windowsHide: true,
    });

    if (result.error) {
      throw result.error;
    }
  } catch {
    // Best effort only. Fall back to direct child signaling.
  }
}

/**
 * Stop child processes robustly to avoid stale servers across repeated local/CI runs.
 */
export async function terminateProcessBestEffort(
  child: ChildProcess | null | undefined,
  label: string,
): Promise<void> {
  if (!child || !child.pid) {
    return;
  }

  const hasLiveProcessGroup = processGroupIsAlive(child.pid);
  const hasLiveDirectProcess = child.exitCode === null && processIsAlive(child.pid);
  if (!hasLiveProcessGroup && !hasLiveDirectProcess) {
    console.log(`[shutdown] ${label}: already stopped (${describeShutdownTarget(child.pid)})`);
    return;
  }

  const signalProcessTree = (signal: NodeJS.Signals): void => {
    if (process.platform === "win32") {
      const force = signal === "SIGKILL";
      console.log(
        `[shutdown] ${label}: sending ${signal} to Windows process tree (${describeShutdownTarget(child.pid!)})`,
      );
      signalWindowsProcessTree(child.pid!, force);
      return;
    }

    try {
      // Negative pid targets the whole spawned process group on POSIX, which is
      // what we want for dev orchestrators that launch grandchildren.
      console.log(`[shutdown] ${label}: sending ${signal} to process group (${describeShutdownTarget(child.pid!)})`);
      process.kill(-child.pid!, signal);
      return;
    } catch {
      // Fall through to direct child signaling.
    }

    try {
      console.log(`[shutdown] ${label}: sending ${signal} to direct process (${describeShutdownTarget(child.pid!)})`);
      child.kill(signal);
    } catch {
      // Best effort only.
    }
  };

  signalProcessTree("SIGTERM");

  for (let i = 0; i < 30; i += 1) {
    const groupAlive = processGroupIsAlive(child.pid);
    const directAlive = processIsAlive(child.pid);
    if (!groupAlive && !directAlive) {
      console.log(`[shutdown] ${label}: exited after SIGTERM (${describeShutdownTarget(child.pid)})`);
      return;
    }
    await sleepMs(100);
  }

  console.log(`[shutdown] ${label}: still alive after SIGTERM, escalating (${describeShutdownTarget(child.pid)})`);
  signalProcessTree("SIGKILL");

  for (let i = 0; i < 20; i += 1) {
    const groupAlive = processGroupIsAlive(child.pid);
    const directAlive = processIsAlive(child.pid);
    if (!groupAlive && !directAlive) {
      console.log(`[shutdown] ${label}: exited after SIGKILL (${describeShutdownTarget(child.pid)})`);
      return;
    }
    await sleepMs(100);
  }

  console.error(`warning: unable to terminate process (${label}) ${describeShutdownTarget(child.pid)}`);
}

export function withDarwinFrameworkLibraryPath(baseEnv: NodeJS.ProcessEnv, runtimeRoot: string): NodeJS.ProcessEnv {
  if (process.platform !== "darwin") {
    return baseEnv;
  }

  // Extracted runtime handoff bundles include the app frameworks, but standalone
  // harness binaries still need help finding those dylibs outside a full build tree.
  const frameworkDirs = [
    path.join(runtimeRoot, "server", "debug", "Oberin Server.app", "Contents", "Frameworks"),
    path.join(runtimeRoot, "client", "debug", "Oberin FX Runtime Harness.app", "Contents", "Frameworks"),
    path.join(runtimeRoot, "client", "debug", "Oberin Client.app", "Contents", "Frameworks"),
  ].filter((dir) => fs.existsSync(dir) && fs.statSync(dir).isDirectory());

  if (frameworkDirs.length === 0) {
    return baseEnv;
  }

  const existing = baseEnv.DYLD_LIBRARY_PATH?.trim();
  const entries = existing && existing.length > 0
    ? [...frameworkDirs, existing]
    : frameworkDirs;

  return {
    ...baseEnv,
    DYLD_LIBRARY_PATH: Array.from(new Set(entries)).join(path.delimiter),
  };
}
