import { runLane } from "./lane";

export default async function Command() {
  await runLane(["--rediscover"], "🔄 Asked Lane to rescan targets");
}
