import type { Capabilities } from "./entities";

export const FIND_ME_VARIANT = "find-and-guide";

/** FindMe is only offered when the backend advertises its variant. */
export function supportsFindMe(capabilities: Capabilities): boolean {
  return capabilities.variants.includes(FIND_ME_VARIANT);
}
