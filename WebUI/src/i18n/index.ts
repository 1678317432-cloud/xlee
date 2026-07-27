import type { LanguageName } from "../types"
import { enUS } from "./en-US"
import { zhCN } from "./zh-CN"

export type LocaleDictionary = typeof zhCN

const locales: Record<LanguageName, LocaleDictionary> = {
  cn: zhCN,
  en: enUS,
}

export function getLocale(language: LanguageName): LocaleDictionary {
  return locales[language]
}
