import { closeMainWindow } from "@raycast/api";
import { runLane } from "./lane";

export default async function Command() {
  await closeMainWindow({ clearRootSearch: true });
  await runLane(["--clipboard"]);
}
