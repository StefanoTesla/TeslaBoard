/**
 * Traduzione degli errori di validazione che il firmware rimanda in
 * `errors[]` (HTTP 500) quando una configurazione viene rifiutata.
 *
 * Il firmware aggiunge due tipi di voce:
 *  - `{ id, error: <int> }`      codice di ritorno di <IOType>::validateJsonCfg()
 *  - `{ id, error: "<stringa>" }` errore emesso da <Module>::validateSecondaryConfig()
 *
 * I codici numerici NON possono essere usati come chiave di traduzione
 * (`errors.gpioValidation.-10` non esiste): vanno mappati.
 */

// codici di ritorno di IOBase::validateJsonCfg()
// vedi lib/IOManager/src/*/*.cpp, tabella riportata nel commento di
// ServoOutput::validateJsonCfg()
export const GPIO_ERROR_KEYS = {
  "-1": "errors.gpioValidation.IOPinNotInt",
  "-2": "errors.gpioValidation.IOdOnNotInt",
  "-3": "errors.gpioValidation.IOdOffNotInt",
  "-4": "errors.gpioValidation.IOInvertNotInt",
  "-8": "errors.gpioValidation.IOMovTimeNotInt",
  "-10": "errors.gpioValidation.IOPinNotUsable",
  "-11": "errors.gpioValidation.VIDefaultValueNotInt",
  "-12": "errors.gpioValidation.VIExpirationNotInt",
};

// errori testuali di SwitchModule::validateSecondaryConfig()
export const SWITCH_ERROR_KEYS = {
  "Type out of range": "errors.gpioValidation.IOTypeOutRange",
  "Too many switches": "errors.switch.tooManySwitches",
  "Invalid uniqueId": "errors.switch.invalidUniqueId",
  "Duplicate uniqueId": "errors.switch.duplicateUniqueId",
  "Unknown uniqueId": "errors.switch.unknownUniqueId",
};

/**
 * @param {number|string} code valore di `entry.error`
 * @param {object} [stringKeys] mappa extra per gli errori testuali del modulo
 * @returns {string|null} chiave di traduzione, oppure null se il testo del
 *   firmware va mostrato così com'è
 */
export function gpioErrorKey(code, stringKeys = {}) {
  if (typeof code === "number") {
    return GPIO_ERROR_KEYS[String(code)] ?? "errors.gpioValidation.IOGenErr";
  }

  const key = String(code ?? "");
  return stringKeys[key] ?? SWITCH_ERROR_KEYS[key] ?? null;
}
