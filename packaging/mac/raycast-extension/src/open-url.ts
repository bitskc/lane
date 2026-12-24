import { closeMainWindow, LaunchProps } from "@raycast/api";
import { runLane } from "./lane";

interface Arguments {
  url: string;
}

export default async function Command(props: LaunchProps<{ arguments: Arguments }>) {
  let url = props.arguments.url ? props.arguments.url.trim() : "";
  if (!url) return;
  if (!url.includes("://") && !url.includes(":")) {
    url = `https://${url}`;
  }
  await closeMainWindow({ clearRootSearch: true });
  await runLane([url]);
}
