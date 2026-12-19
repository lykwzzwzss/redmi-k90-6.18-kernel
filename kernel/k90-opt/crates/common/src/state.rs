//! 全局统一场景状态机与热预算仲裁结构。

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SceneMode {
    ScreenOff,
    DailyIdle,
    Interactive,
    Gaming,
}

impl SceneMode {
    pub fn as_str(&self) -> &'static str {
        match self {
            SceneMode::ScreenOff => "screen-off",
            SceneMode::DailyIdle => "daily-idle",
            SceneMode::Interactive => "interactive",
            SceneMode::Gaming => "gaming",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ThermalLevel {
    Normal,
    Warm,     // 阶段 1：优先收紧后台冻结
    Hot,      // 阶段 2：优先降低充电电流（边玩边充保帧率）
    Critical, // 阶段 3：阶梯柔化 Prime/Perf/GPU 上限
}

impl ThermalLevel {
    pub fn as_str(&self) -> &'static str {
        match self {
            ThermalLevel::Normal => "normal",
            ThermalLevel::Warm => "warm",
            ThermalLevel::Hot => "hot",
            ThermalLevel::Critical => "critical",
        }
    }
}

#[derive(Debug, Clone)]
pub struct SystemSnapshot {
    pub scene: SceneMode,
    pub is_charging: bool,
    pub soc_temp_mc: i32,
    pub battery_temp_mc: i32,
    pub skin_temp_mc: i32,
    pub psi_mem_some_avg10: f32,
    pub psi_mem_full_avg10: f32,
    pub mem_available_kb: u64,
    pub screen_on: bool,
    pub thermal_level: ThermalLevel,
    pub foreground_pkg: String,
}

impl Default for SystemSnapshot {
    fn default() -> Self {
        Self {
            scene: SceneMode::DailyIdle,
            is_charging: false,
            soc_temp_mc: 32_000,
            battery_temp_mc: 30_000,
            skin_temp_mc: 30_000,
            psi_mem_some_avg10: 0.0,
            psi_mem_full_avg10: 0.0,
            mem_available_kb: 0,
            screen_on: true,
            thermal_level: ThermalLevel::Normal,
            foreground_pkg: String::new(),
        }
    }
}
