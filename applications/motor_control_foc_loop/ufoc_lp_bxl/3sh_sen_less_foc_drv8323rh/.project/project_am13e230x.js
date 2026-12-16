
const path = require('path')

function getExampleProperties() {
    let buildCombo = [
        { cgt: "ti_arm_clang" },
        { cgt: "iar_arm" },
        { cgt: "gcc_arm" },
    ]
    let examples = []

    buildCombo.forEach( build => {
        examples.push({
            name: "3sh_sen_less_foc_drv8323rh",
            testConfig: {
                testId: "MSDK-868",
            },
            path: path.resolve(__dirname, ".."),
            cpu: "m33",
            cpuCore: "m33",
            board: "am13e230x_lp",
            os: "nortos",
            cgt: build.cgt,
            unsupportedcgt: ["keil_arm_clang"],
            tiSdkConfig: "default",
            libraries: [
                "arch",
                "cmsis_core",
                "CMSISDSP",
                "driverlib",
                "mathlib_fastrts",
                "motorvision_lib",
                "motor_control_sensorless_foc",
                "motor_control_3shunt_drv8323rh",
                "realtimelib",
                "utils",
            ],
            files: [
                "isr.c",
                "main.c",
                "main.h",
                "system_config/system_config.h",
                "system_config/system_config.c",
                "system_config/mtr1_init.c",
                "system_config/mtr1_init.h",
                "system_config/user_motor.h",
                "system_config/mtr_config.h",
                "motorvision_config/motorvision_hash.c",              // REQUIRED — compiled
                "motorvision_config/motorvision_hash_variables.json", // OPTIONAL — IDE tree only
            ],
            includes: [
                "system_config",
                "motorvision_config",
            ],
            defines: [
                "BSXL8323RH_REVB",
                "MOTOR_THREE_SHUNT",
                "DATALOGF2_EN",
                "_FULL_FAST_LIB",
            ],
            isSysCfgEnabled: true,
            sysCfgFileName: "3sh_sen_less_foc_drv8323rh.syscfg",
            readme: {},
            additionalInstallDirs: ["system_config","motorvision_config"],
        })
    })
    return examples;
}

module.exports = {
    getExampleProperties,
}