import { showHUD } from "@raycast/api";
import { spawn } from "child_process";

const LANE = "/Applications/Lane.app/Contents/MacOS/lane";

// When Lane is not running yet, this process becomes the app. It must not be
// tied to Raycast, which unloads the command as soon as it returns.
export async function runLane(args: string[], okHud?: string) {
  try {
    const child = spawn(LANE, args, { detached: true, stdio: "ignore" });
    await new Promise<void>((resolve, reject) => {
      child.once("spawn", resolve);
      child.once("error", reject);
    });
    child.unref();
  } catch {
    await showHUD("❌ Could not reach Lane.app");
    return;
  }
  if (okHud) await showHUD(okHud);
}
