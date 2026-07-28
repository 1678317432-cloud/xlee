import type { LanguageName } from "../types"
import enUS from "./en.json"
import zhCN from "./zh.json"

export type LocaleDictionary = typeof zhCN

const locales: Record<LanguageName, LocaleDictionary> = {
  cn: zhCN,
  en: enUS,
}

export function getLocale(language: LanguageName): LocaleDictionary {
  return locales[language]
}
