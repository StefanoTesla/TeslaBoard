<template>
  <Card
    v-if="t('coverC')"
    :moduleName="t('coverC.title')"
    :dataLoaded="dataLoaded"
    :statusClass="statusClass"
  >
    <!-- Module Header Setting -->
  <div class="module-header">
    <div class="module-header-title">{{ t("gen.moduleSetting") }}</div>
    <div class="mb-4">
      <div class="module-header-content">
        <div class="flex">
          <div class="txt pr-2">
            {{ t("gen.moduleIs") }}
          </div>
          <div class="module_toggle">
            <label class="toggle" for="coverc_module_state">
              <input
                class="toggle__input"
                name=""
                type="checkbox"
                id="coverc_module_state"
                v-model="coverC.enable"
                @change="validate()"
              />
              <div class="toggle__fill"></div>
            </label>
          </div>
        </div>

        <div class="flex">
          {{ t("gen.uiOrder") }}
          <select id="coverc_order" v-model.number="coverC.uiOrder">
            <option :value=1>1</option>
            <option :value=2>2</option>
            <option :value=3>3</option>
            <option :value=4>4</option>
          </select>
        </div>
        <div class="flex">
          {{ t("gen.modIdent") }}
          <input
            id="coverc_module_name"
            class="identifier"
            type="text"
            v-model="coverC.identifier"
          />
        </div>
      </div>
    </div>
  </div>


    <div v-if="coverC.enable">
      <div class="card mb-4">
        <div class="flex justify-evenly">
          <p class="font-bold">{{ t('coverC.calibrator') }}</p>
          <label class="toggle" for="coverc_calib_present">
            <input
              class="toggle__input"
              name=""
              type="checkbox"
              id="coverc_calib_present"
              v-model="coverC.calibrator.enable"
              @change="validate()"
            />
            <div class="toggle__fill"></div>
          </label>
        </div>

        <div v-if="coverC.calibrator.enable">
          <PWM
            :t="t"
            :index="0"
            :swi="coverC.calibrator.outPWM"
            @update:validated="handleValidation"
            @update:pinUsed="updateCalibratorPin"
          />
        </div>
      </div>

      <div class="card mb-4">
        <div class="flex justify-evenly">
          <p class="font-bold">{{ t('coverC.cover') }}</p>
          
          <label class="toggle" for="coverc_cover_present">
            <input
              class="toggle__input"
              name=""
              type="checkbox"
              id="coverc_cover_present"
              v-model="coverC.cover.enable"
              @change="validate()"
            />
            <div class="toggle__fill"></div>
          </label>
        </div>

      <div v-if="coverC.cover.enable">
        <div class="grid grid-cols-2">
          <div>
            <div class="setting_row">
              <p>{{ t('coverC.setting.cover.openPos') }}</p>
              <div class="input_with_unit">
                <span class="unit">%</span
                ><input
                  :id="`cover_open_pos`"
                  :class="['with_unit', openPosValid ? 'validation_error' : '']"
                  type="number"
                  v-model="coverC.cover.openPos"
                  @change="validate()"
                />
              </div>
            </div>
            <div class="setting_row">
              <p>{{ t('coverC.setting.cover.closePos') }}</p>
              <div class="input_with_unit">
                <span class="unit">%</span
                ><input
                  :id="`cover_close_pos`"
                  :class="[
                    'with_unit',
                    closePosValid ? 'validation_error' : '',
                  ]"
                  type="number"
                  v-model="coverC.cover.closePos"
                  @change="validate()"
                />
              </div>
            </div>
          </div>


          <div>
            <Servo
              :t="t"
              :index="1"
              :swi="coverC.cover.outServo"
              @update:validated="handleValidation"
              @update:pinUsed="updateCoverPin"
            />
          </div>
          </div>
            <div class="flex justify-evenly">
              <p>{{ t('coverC.setting.cover.storePos') }}</p>
                <label class="toggle" for="coverc_cover_store">
                  <input
                    class="toggle__input"
                    name=""
                    type="checkbox"
                    id="coverc_cover_store"
                    v-model="coverC.cover.storePos"
                    @change="validate()"
                  />
                  <div class="toggle__fill"></div>
                </label>
            </div>
        </div>
      </div>
    </div>

    <div class="config_buttons">
      <button class="green cursor-pointer" @click="getOriginal()">
        {{ t('gen.loadFromBoard') }}
      </button>
      <button
        :class="[
          validationState ? 'red cursor-pointer' : 'black cursor-not-allowed',
        ]"
        @click="saveData()"
      >
        {{ t('gen.save') }}
      </button>
    </div>
  </Card>
</template>

<script setup>
import { ref, onMounted, watch } from "vue";
import { toast } from "vue3-toastify";
import Card from "../Card.vue";
import PWM from "../IOBase/PWM.vue";
import Servo from "../IOBase/Servo.vue";
import { gpioErrorKey } from "../../composables/gpioErrors";
import { useValidator } from "../../composables/Validator";

const { isGreaterThan, isNegative, isInvalidPin } = useValidator();

const props = defineProps({
  t: Function,
  reboot: Boolean,
});

const emit = defineEmits(["update:reboot", "update:pinUsed"]);

const coverC = ref({});
const pinUsed = ref([]);

const originalData = ref({});
let dataLoaded = ref(false);
let statusClass = ref("green");
let openPosValid = ref(false);
let closePosValid = ref(false);
let validation = ref([]);
let validationState = ref(true);

const handleValidation = (data) => {
  const { index, isValid } = data;
  validation.value[index] = isValid;
};

const validate = () => {
  validationState.value = false;
  statusClass.value = "red";

  if (coverC.value.cover.enable) {
    coverC.value.cover.openPos = parseInt(coverC.value.cover.openPos);
    openPosValid.value = false;
    if (isNegative(coverC.value.cover.openPos)) {
      openPosValid.value = true;
      errorResponseNotify(props.t('errors.general.negativeValue'));
      return;
    }
    if (isGreaterThan(coverC.value.cover.openPos, 100)) {
      openPosValid.value = true;
      const errorMessage = props.t('errors.general.greaterThan') + " 100";
      errorResponseNotify(errorMessage);
      return;
    }
    coverC.value.cover.closePos = parseInt(coverC.value.cover.closePos);
    closePosValid.value = false;
    if (isNegative(coverC.value.cover.closePos)) {
      closePosValid.value = true;
      errorResponseNotify(props.t('errors.general.negativeValue'));
      return;
    }

    if (isGreaterThan(coverC.value.cover.closePos, 100)) {
      closePosValid.value = true;
      const errorMessage = props.t('errors.general.greaterThan') + " 100";
      errorResponseNotify(errorMessage);
      return;
    }

    if(isInvalidPin(coverC.value.cover.outServo.pin,"output")){
      const errorMessage = props.t('errors.general.IOPinNotUsable') + coverC.value.cover.outServo.pin;
      errorResponseNotify(errorMessage);
      return
    }
  }

  if(coverC.value.calibrator.enable){
    if(isInvalidPin(coverC.value.calibrator.outPWM.pin,"output")){
      return
    }
  }
  validationState.value = true;
  statusClass.value = "green";
};

const getOriginal = () => {
  coverC.value = JSON.parse(JSON.stringify(originalData.value));
};

const fetchData = async () => {
  try {
    const ip = import.meta.env.VITE_API_IP;
    const response = await fetch(ip + "/api/coverc/cfg");
    if (!response.ok) {
      throw new Error("Network response was not ok");
    }
    const data = await response.json();
    coverC.value = data;
    dataLoaded.value = true;

    if (!coverC.value.cover.outServo) {
      coverC.value.cover.outServo = {};
    }

    if (!coverC.value.calibrator.outPWM) {
      coverC.value.calibrator.outPWM = {};
    }
    updatePinsforObserver(data);
    setupWatch();
    if (data.reboot) {
      statusClass.value = "orange";
    }

    originalData.value = JSON.parse(JSON.stringify(coverC.value));
  } catch (error) {
    console.error("Errore durante la chiamata API:", error);
  }
};

const saveData = async () => {
  if (!validationState.value) {
    errorResponseNotify(props.t('errors.general.validationFailed'));
    return;
  }

  try {
    const ip = import.meta.env.VITE_API_IP;
    const response = await fetch(ip + "/api/coverc/cfg", {
      method: "POST",
      headers: {
        Accept: "application/json, text/plain, */*",
        "Content-Type": "application/json",
      },
      body: JSON.stringify(coverC.value),
    });

    const data = await response.json();
    if (!response.ok) throw { status: response.status, data };
    cmdExecutedNotify();

    if (data.reboot) {
      console.log("reboot needed");
      emit("update:reboot", true);
      statusClass.value = "orange";
    }
  } catch (err) {
    if (err?.status === 500 && Array.isArray(err.data?.errors)) {
      err.data.errors.forEach((e) =>
        typeof e === "object"
          ? handleStructuredError(e)
          : errorResponseNotify(e)
      );
    } else {
      errorResponseNotify(
        err?.message || props.t('errors.general.configRejected')
      );
    }
  }
};

const handleStructuredError = (e) => {
  let msg;
  let pinName;
  switch (e.id) {
    case 1:
      pinName = props.t('coverC.calibrator');
      break;
    case 2:
      pinName = props.t('coverC.cover');
      break;
    default:
      pinName = `Pin ${e.id}`;
  }

  const key = gpioErrorKey(e.error);
  msg = pinName + ": " + (key ? props.t(key) : String(e.error));
  errorResponseNotify(msg);
};

const cmdExecutedNotify = () => {
  toast.success(props.t('gen.configSaved'), {
    autoClose: 500,
  });
};

const errorResponseNotify = (errorMessage) => {
  toast.error(errorMessage, {
    autoClose: 3000,
  });
};

onMounted(() => {
  fetchData();
});

function setupWatch() {
  watch(
    () => [
      validation.value,
      coverC.value.calibrator.enable,
      coverC.value.cover.enable,
    ],
    () => {
      if (coverC.value.calibrator.enable && validation.value[0] === false) {
        validationState.value = false;
      } else if (coverC.value.cover.enable && validation.value[1] === false) {
        validationState.value = false;
      } else {
        validationState.value = true;
      }
    },
    { deep: true }
  );
}

const updatePinsforObserver = (data) => {
  pinUsed.value = [];
  pinUsed.value[0] = { pin: data.calibrator.outPWM.pin, type: 3, module: 2 };
  pinUsed.value[1] = { pin: data.cover.outServo.pin, type: 4, module: 2 };
  emit("update:pinUsed", pinUsed.value);
};

const updateCalibratorPin = (data) => {
  pinUsed.value[0] = { pin: data.pin, type: 3, module: 2 };
  emit("update:pinUsed", pinUsed.value);
};

const updateCoverPin = (data) => {
  pinUsed.value[1] = { pin: data.pin, type: 4, module: 2 };
  emit("update:pinUsed", pinUsed.value);
};
</script>
