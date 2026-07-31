type ParameterRangeMetadata = {
  min: number
  max: number
  interval: number
  skew: number
}

type ParameterChoice = {
  value: number
  normalizedValue: number
}

function clamp(value: number, minimum: number, maximum: number) {
  return Math.max(minimum, Math.min(maximum, value))
}

function nearestChoice(
  choices: readonly ParameterChoice[],
  value: number,
  field: keyof ParameterChoice,
) {
  return choices.reduce<ParameterChoice | null>((nearest, choice) => {
    if (!Number.isFinite(choice[field])) return nearest
    if (!nearest) return choice
    return Math.abs(choice[field] - value) < Math.abs(nearest[field] - value)
      ? choice
      : nearest
  }, null)
}

export function normalizedToPlainValue(
  metadata: ParameterRangeMetadata,
  choices: readonly ParameterChoice[],
  normalizedValue: number,
) {
  const normalized = clamp(
    Number.isFinite(normalizedValue) ? normalizedValue : 0,
    0,
    1,
  )
  const choice = nearestChoice(choices, normalized, "normalizedValue")
  if (choice) return choice.value

  const minimum = Number.isFinite(metadata.min) ? metadata.min : 0
  const maximum = Number.isFinite(metadata.max) ? metadata.max : 1
  const skew = Number.isFinite(metadata.skew) && metadata.skew > 0
    ? metadata.skew
    : 1
  const proportion = skew !== 1 && normalized > 0
    ? Math.exp(Math.log(normalized) / skew)
    : normalized
  const unsnapped = minimum + (maximum - minimum) * proportion
  const interval = Number.isFinite(metadata.interval) && metadata.interval > 0
    ? metadata.interval
    : 0
  const snapped = interval > 0
    ? minimum + interval * Math.floor((unsnapped - minimum) / interval + 0.5)
    : unsnapped
  return clamp(snapped, minimum, maximum)
}

export function plainToNormalizedValue(
  metadata: ParameterRangeMetadata,
  choices: readonly ParameterChoice[],
  plainValue: number,
) {
  const choice = nearestChoice(choices, plainValue, "value")
  if (choice) return clamp(choice.normalizedValue, 0, 1)

  const minimum = Number.isFinite(metadata.min) ? metadata.min : 0
  const maximum = Number.isFinite(metadata.max) ? metadata.max : 1
  if (!(maximum > minimum)) return 0
  const interval = Number.isFinite(metadata.interval) && metadata.interval > 0
    ? metadata.interval
    : 0
  const requested = clamp(
    Number.isFinite(plainValue) ? plainValue : minimum,
    minimum,
    maximum,
  )
  const snapped = interval > 0
    ? minimum + interval * Math.floor((requested - minimum) / interval + 0.5)
    : requested
  const proportion = clamp((snapped - minimum) / (maximum - minimum), 0, 1)
  const skew = Number.isFinite(metadata.skew) && metadata.skew > 0
    ? metadata.skew
    : 1
  return skew === 1 ? proportion : Math.pow(proportion, skew)
}
