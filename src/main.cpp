#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <cctype>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

constexpr int SCREEN_WIDTH = 960;
constexpr int SCREEN_HEIGHT = 540;
constexpr float GROUND_Y = SCREEN_HEIGHT - 70.0f;
constexpr int TARGET_FPS = 60;
constexpr int TOTAL_LEVELS = 100;

float clampf(float value, float min, float max) {
  return std::max(min, std::min(max, value));
}

Vector2 addVec(const Vector2 &a, const Vector2 &b) {
  return Vector2{a.x + b.x, a.y + b.y};
}

std::string toLower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::mt19937 &Rng() {
  static std::mt19937 engine{std::random_device{}()};
  return engine;
}

float RandRange(float min, float max) {
  std::uniform_real_distribution<float> dist(min, max);
  return dist(Rng());
}

bool Chance(float probability) {
  std::bernoulli_distribution dist(probability);
  return dist(Rng());
}

struct Background {
  std::string name;
  Texture2D texture{};
  int width = SCREEN_WIDTH;
  bool loaded = false;
};

struct CharacterSkin {
  std::string name;
  std::map<std::string, std::vector<Texture2D>> animations;
  Vector2 frameSize{36.0f, 72.0f};
};

struct EnemySkin {
  std::string name;
  std::map<std::string, std::vector<Texture2D>> animations;
  Vector2 frameSize{40.0f, 70.0f};
};

void UnloadAnimations(std::map<std::string, std::vector<Texture2D>> &anims) {
  for (auto &pair : anims) {
    for (Texture2D &tex : pair.second) {
      if (tex.id != 0) UnloadTexture(tex);
    }
  }
  anims.clear();
}

std::optional<std::string> InferCharacterState(const std::string &lower) {
  if (lower.find("idle") != std::string::npos) return "idle";
  if (lower.find("run") != std::string::npos || lower.find("walk") != std::string::npos) return "run";
  if (lower.find("shot") != std::string::npos || lower.find("shoot") != std::string::npos) return "shoot";
  if (lower.find("hurt") != std::string::npos || lower.find("damage") != std::string::npos) return "hurt";
  if (lower.find("grenade") != std::string::npos) return "grenade";
  if (lower.find("jump") != std::string::npos) return "jump";
  return std::nullopt;
}

std::optional<std::string> InferEnemyState(const std::string &lower) {
  if (lower.find("run") != std::string::npos || lower.find("walk") != std::string::npos) return "run";
  if (lower.find("attack") != std::string::npos || lower.find("bite") != std::string::npos) return "attack";
  if (lower.find("idle") != std::string::npos) return "idle";
  if (lower.find("jump") != std::string::npos) return "jump";
  return std::nullopt;
}

std::vector<Texture2D> SliceAnimation(Image &sheet) {
  std::vector<Texture2D> frames;
  if (!sheet.data) return frames;
  int frameHeight = sheet.height;
  int frameWidth = (frameHeight > 0) ? frameHeight : sheet.width;
  int columns = std::max(1, sheet.width / frameWidth);
  for (int i = 0; i < columns; ++i) {
    Rectangle src{static_cast<float>(i * frameWidth), 0.0f, static_cast<float>(frameWidth),
                  static_cast<float>(frameHeight)};
    Image frame = ImageFromImage(sheet, src);
    Texture2D tex = LoadTextureFromImage(frame);
    UnloadImage(frame);
    if (tex.id != 0) frames.push_back(tex);
  }
  return frames;
}

std::vector<CharacterSkin> LoadCharacterSkins(const fs::path &assetRoot, int targetHeight = 90) {
  std::vector<CharacterSkin> skins;
  fs::path skinDir = assetRoot / "gunman";
  if (fs::exists(skinDir) && fs::is_directory(skinDir)) {
    for (const auto &folder : fs::directory_iterator(skinDir)) {
      if (!folder.is_directory()) continue;
      CharacterSkin skin;
      skin.name = folder.path().filename().string();
      for (const auto &entry : fs::directory_iterator(folder)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".png") continue;
        auto state = InferCharacterState(toLower(entry.path().filename().string()));
        if (!state) continue;
        Image img = LoadImage(entry.path().string().c_str());
        if (!img.data) continue;
        float scale = static_cast<float>(targetHeight) / static_cast<float>(img.height);
        int newW = static_cast<int>(img.width * scale);
        int newH = targetHeight;
        ImageResize(&img, newW, newH);
        auto frames = SliceAnimation(img);
        UnloadImage(img);
        if (!frames.empty()) {
          skin.animations[*state] = std::move(frames);
          skin.frameSize = Vector2{static_cast<float>(skin.animations[*state][0].width),
                                   static_cast<float>(skin.animations[*state][0].height)};
        }
      }
      if (skin.animations.empty()) continue;
      // Fallbacks similar to Python.
      if (!skin.animations.count("run") && skin.animations.count("walk")) {
        skin.animations["run"] = skin.animations["walk"];
      }
      if (!skin.animations.count("jump") && skin.animations.count("run")) {
        skin.animations["jump"] = skin.animations["run"];
      }
      if (!skin.animations.count("grenade") && skin.animations.count("jump")) {
        skin.animations["grenade"] = skin.animations["jump"];
      }
      if (!skin.animations.count("shoot") && skin.animations.count("run")) {
        skin.animations["shoot"] = skin.animations["run"];
      }
      if (!skin.animations.count("hurt")) {
        if (skin.animations.count("jump"))
          skin.animations["hurt"] = skin.animations["jump"];
        else if (skin.animations.count("idle"))
          skin.animations["hurt"] = skin.animations["idle"];
      }
      if (!skin.animations.count("idle")) {
        if (skin.animations.count("run")) skin.animations["idle"] = skin.animations["run"];
      }
      skins.push_back(std::move(skin));
    }
  }
  if (skins.empty()) {
    CharacterSkin placeholder;
    placeholder.name = "Operative";
    Image img = GenImageColor(36, 72, Color{40, 180, 255, 255});
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    placeholder.animations["idle"] = {tex};
    placeholder.animations["run"] = {tex};
    placeholder.animations["jump"] = {tex};
    placeholder.frameSize = Vector2{static_cast<float>(tex.width), static_cast<float>(tex.height)};
    skins.push_back(std::move(placeholder));
  }
  return skins;
}

std::vector<EnemySkin> LoadEnemySkins(const fs::path &assetRoot, int targetHeight = 80) {
  std::vector<EnemySkin> skins;
  fs::path enemyDir = assetRoot / "enemy";
  if (fs::exists(enemyDir) && fs::is_directory(enemyDir)) {
    for (const auto &folder : fs::directory_iterator(enemyDir)) {
      if (!folder.is_directory()) continue;
      EnemySkin skin;
      skin.name = folder.path().filename().string();
      for (const auto &entry : fs::directory_iterator(folder)) {
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".png") continue;
        auto state = InferEnemyState(toLower(entry.path().filename().string()));
        if (!state) continue;
        Image img = LoadImage(entry.path().string().c_str());
        if (!img.data) continue;
        float scale = static_cast<float>(targetHeight) / static_cast<float>(img.height);
        int newW = static_cast<int>(img.width * scale);
        int newH = targetHeight;
        ImageResize(&img, newW, newH);
        auto frames = SliceAnimation(img);
        UnloadImage(img);
        if (!frames.empty()) {
          skin.animations[*state] = std::move(frames);
          if (skin.frameSize.x == 0 || skin.frameSize.y == 0) {
            skin.frameSize = Vector2{static_cast<float>(skin.animations[*state][0].width),
                                     static_cast<float>(skin.animations[*state][0].height)};
          }
        }
      }
      if (!skin.animations.count("run")) continue;
      if (!skin.animations.count("idle")) skin.animations["idle"] = skin.animations["run"];
      skins.push_back(std::move(skin));
    }
  }
  if (skins.empty()) {
    EnemySkin placeholder;
    placeholder.name = "Zombie";
    Image img = GenImageColor(40, 70, Color{200, 80, 80, 255});
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    placeholder.animations["run"] = {tex};
    placeholder.animations["idle"] = {tex};
    placeholder.frameSize = Vector2{static_cast<float>(tex.width), static_cast<float>(tex.height)};
    skins.push_back(std::move(placeholder));
  }
  return skins;
}

struct Bullet {
  Vector2 pos{};
  Vector2 velocity{};
  float ttl = 1.5f;
  float age = 0.0f;

  void Update(float dt) {
    age += dt;
    pos.x += velocity.x * dt;
    pos.y += velocity.y * dt;
  }

  bool Alive() const {
    return age <= ttl && pos.x > -50 && pos.x < SCREEN_WIDTH + 50 && pos.y > -50 && pos.y < SCREEN_HEIGHT + 50;
  }

  void Draw() const {
    DrawRectangleV(Vector2{pos.x - 3, pos.y - 3}, Vector2{6, 6}, Color{253, 238, 116, 255});
  }
};

struct Grenade {
  Vector2 pos{};
  Vector2 velocity{};
  float gravity = 900.0f;
  float timer = 0.0f;
  float fuse = 1.2f;
  bool exploded = false;
  float radius = 120.0f;
  float damage = 120.0f;

  void Update(float dt) {
    if (exploded) return;
    velocity.y += gravity * dt;
    pos.x += velocity.x * dt;
    pos.y += velocity.y * dt;
    float ground = GROUND_Y - 8.0f;
    if (pos.y >= ground) {
      pos.y = ground;
      velocity.y *= -0.35f;
      velocity.x *= 0.7f;
      if (std::fabs(velocity.y) < 40.0f) {
        exploded = true;
      }
    }
    timer += dt;
    if (timer >= fuse) {
      exploded = true;
    }
  }

  void Draw() const {
    DrawCircleV(pos, 6.0f, Color{255, 170, 40, 255});
  }
};

struct Enemy {
  Vector2 pos{static_cast<float>(SCREEN_WIDTH), GROUND_Y};
  Vector2 size{48.0f, 78.0f};
  float speed = 90.0f;
  float maxHp = 80.0f;
  float hp = 80.0f;
  float damage = 30.0f;
  bool boss = false;
  const EnemySkin *skin = nullptr;
  std::string animState = "run";
  size_t animFrame = 0;
  float animTimer = 0.0f;
  float animDuration = 0.12f;

  Rectangle Rect() const {
    float headAdjust = boss ? 0.0f : size.y * 0.08f;  // drop hitbox slightly so headshots align better
    return Rectangle{pos.x - size.x / 2.0f, pos.y - size.y / 2.0f + headAdjust, size.x, size.y - headAdjust};
  }

  void Update(float dt) {
    pos.x -= speed * dt;
    animTimer += dt;
    if (skin) {
      const auto &frames = skin->animations.count(animState) ? skin->animations.at(animState) : std::vector<Texture2D>{};
      if (!frames.empty() && animTimer >= animDuration) {
        animTimer = 0.0f;
        animFrame = (animFrame + 1) % frames.size();
      }
    }
  }

  void Draw() const {
    const Texture2D *frame = nullptr;
    if (skin && skin->animations.count(animState)) {
      const auto &frames = skin->animations.at(animState);
      if (!frames.empty()) frame = &frames[animFrame % frames.size()];
    }
    if (frame && frame->id != 0) {
      Rectangle src{0, 0, static_cast<float>(frame->width), static_cast<float>(frame->height)};
      Rectangle dst{pos.x, pos.y, static_cast<float>(frame->width), static_cast<float>(frame->height)};
      // flip horizontally
      src.width = -src.width;
      DrawTexturePro(*frame, src, dst, Vector2{frame->width / 2.0f, frame->height / 2.0f}, 0.0f, WHITE);
    } else {
      Color bodyColor = boss ? Color{90, 30, 30, 255} : Color{209, 64, 64, 255};
      DrawRectangleRec(Rect(), bodyColor);
    }
    float barWidth = std::max(20.0f, size.x * 0.7f);
    float ratio = clampf(hp / std::max(1.0f, maxHp), 0.0f, 1.0f);
    float x = pos.x - barWidth / 2.0f;
    float y = pos.y - size.y / 2.0f - 12.0f;
    DrawRectangle(x, y, barWidth, 6, Color{60, 60, 60, 255});
    DrawRectangle(x, y, barWidth * ratio, 6, Color{200, 50, 50, 255});
    DrawRectangleLines(x, y, barWidth, 6, Color{10, 10, 10, 255});
  }
};

enum class PickupKind { Health, Ammo, Grenade, Upgrade };

struct Pickup {
  PickupKind kind = PickupKind::Health;
  Vector2 pos{};
  float radius = 12.0f;
  float scrollSpeed = 40.0f;
  double spawnTime = 0.0;
  float lifeTime = 12.0f;
  float bobPhase = 0.0f;
  int payload = 0;

  void Update(float dt) { pos.x -= scrollSpeed * dt; }

  bool Alive(double now) const {
    return (now - spawnTime) <= lifeTime && pos.x > -radius && pos.x < SCREEN_WIDTH + radius;
  }

  Rectangle Rect() const { return Rectangle{pos.x - radius, pos.y - radius, radius * 2.0f, radius * 2.0f}; }

  void Draw(double now) const {
    float bob = std::sin(static_cast<float>(now * 5.0) + bobPhase) * 3.0f;
    Color color{98, 196, 102, 255};
    switch (kind) {
      case PickupKind::Health: color = Color{98, 196, 102, 255}; break;
      case PickupKind::Ammo: color = Color{244, 198, 70, 255}; break;
      case PickupKind::Grenade: color = Color{255, 150, 80, 255}; break;
      case PickupKind::Upgrade: color = Color{130, 210, 255, 255}; break;
    }
    DrawCircleV(Vector2{pos.x, pos.y + bob}, radius, color);
  }
};

enum class WeaponMode { Gun, Grenade };
enum class Mode { Menu, Customize, Settings, Playing, Paused };

struct Player {
  Vector2 pos{SCREEN_WIDTH * 0.2f, GROUND_Y};
  Vector2 size{38.0f, 90.0f};
  float vx = 0.0f;
  float vy = 0.0f;
  bool onGround = true;
  int facing = 1;
  bool jumpHeld = false;
  bool alive = true;

  float walkSpeed = 230.0f;
  float runSpeed = 360.0f;
  float jumpStrength = 520.0f;
  float gravity = 1400.0f;

  int maxHealth = 100;
  float health = 100.0f;

  WeaponMode weapon = WeaponMode::Gun;
  int grenades = 3;
  int maxGrenades = 8;
  float grenadeCooldown = 0.9f;
  double lastGrenade = 0.0;

  int magSize = 8;
  int ammoInMag = 8;
  int reserveAmmo = 24;
  float bulletDamage = 35.0f;
  float fireRate = 0.15f;
  double lastShot = 0.0;
  bool reloading = false;
  float reloadDuration = 1.1f;
  double reloadFinish = 0.0;

  const CharacterSkin *skin = nullptr;
  std::string animState = "idle";
  size_t animFrame = 0;
  float animTimer = 0.0f;
  float shootTimer = 0.0f;
  float hurtTimer = 0.0f;
  float animFrameDuration = 0.08f;

  Rectangle Rect() const {
    return Rectangle{pos.x - size.x / 2.0f, pos.y - size.y / 2.0f, size.x, size.y};
  }

  Vector2 GunAnchor() const {
    float offsetX = size.x * 0.4f * static_cast<float>(facing);
    float offsetY = size.y * 0.05f;
    return Vector2{pos.x + offsetX, pos.y + offsetY};
  }

  bool StartReload(double now) {
    if (reloading || ammoInMag >= magSize || reserveAmmo <= 0) return false;
    reloading = true;
    reloadFinish = now + reloadDuration;
    return true;
  }

  void FinishReload(double now) {
    if (reloading && now >= reloadFinish) {
      int needed = magSize - ammoInMag;
      int load = std::min(needed, reserveAmmo);
      ammoInMag += load;
      reserveAmmo -= load;
      reloading = false;
    }
  }

  bool CanShoot(double now) const {
    return alive && !reloading && ammoInMag > 0 && (now - lastShot) >= fireRate;
  }

  std::optional<Bullet> Shoot(double now, Vector2 target) {
    if (!CanShoot(now)) return std::nullopt;
    Vector2 anchor = GunAnchor();
    Vector2 dir{target.x - anchor.x, target.y - anchor.y};
    if (dir.x == 0 && dir.y == 0) dir.x = static_cast<float>(facing);
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len == 0) return std::nullopt;
    dir.x /= len;
    dir.y /= len;
    Vector2 muzzle{anchor.x + dir.x * 28.0f, anchor.y + dir.y * 28.0f};
    Bullet b;
    b.pos = muzzle;
    b.velocity = Vector2{dir.x * 620.0f, dir.y * 620.0f};
    lastShot = now;
    ammoInMag -= 1;
    shootTimer = 0.2f;
    if (ammoInMag == 0 && reserveAmmo > 0) {
      StartReload(now);
    }
    return b;
  }

  bool CanThrow(double now) const {
    return weapon == WeaponMode::Grenade && grenades > 0 && (now - lastGrenade) >= grenadeCooldown;
  }

  std::optional<Grenade> Throw(double now, Vector2 target) {
    if (!CanThrow(now)) return std::nullopt;
    Vector2 anchor = GunAnchor();
    Vector2 dir{target.x - anchor.x, target.y - anchor.y};
    if (dir.x == 0 && dir.y == 0) {
      dir.x = static_cast<float>(facing);
      dir.y = -0.3f;
    }
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len == 0) return std::nullopt;
    dir.x /= len;
    dir.y /= len;
    Grenade g;
    g.pos = anchor;
    g.velocity = Vector2{dir.x * 380.0f, dir.y * 380.0f - 200.0f};
    lastGrenade = now;
    grenades -= 1;
    shootTimer = 0.25f;
    return g;
  }

  void TakeDamage(float amount) {
    if (!alive) return;
    health = clampf(health - amount, 0.0f, static_cast<float>(maxHealth));
    if (health <= 0.0f) alive = false;
    hurtTimer = 0.3f;
  }

  void Heal(float amount) { health = clampf(health + amount, 0.0f, static_cast<float>(maxHealth)); }

  void ApplySkin(const CharacterSkin *s) {
    skin = s;
    if (skin && !skin->animations.empty()) {
      size = Vector2{std::max(32.0f, skin->frameSize.x * 0.6f), skin->frameSize.y};
      pos.y = GROUND_Y - size.y / 2.0f;
    }
    animState = "idle";
    animFrame = 0;
    animTimer = 0.0f;
    shootTimer = 0.0f;
    hurtTimer = 0.0f;
  }

  void UpdateAnimation(float dt) {
    if (hurtTimer > 0.0f) hurtTimer = std::max(0.0f, hurtTimer - dt);
    if (shootTimer > 0.0f) shootTimer = std::max(0.0f, shootTimer - dt);
    if (!skin || skin->animations.empty()) return;
    std::string desired = "idle";
    if (hurtTimer > 0.0f && skin->animations.count("hurt")) {
      desired = "hurt";
    } else if (!onGround && skin->animations.count("jump")) {
      desired = "jump";
    } else if (weapon == WeaponMode::Grenade && skin->animations.count("grenade") && shootTimer <= 0.0f &&
               std::fabs(vx) < 30.0f && onGround) {
      desired = "grenade";
    } else if (shootTimer > 0.0f && skin->animations.count("shoot")) {
      desired = "shoot";
    } else if (std::fabs(vx) > 20.0f && skin->animations.count("run")) {
      desired = "run";
    } else if (skin->animations.count("idle")) {
      desired = "idle";
    }
    if (desired != animState) {
      animState = desired;
      animFrame = 0;
      animTimer = 0.0f;
    }
    auto it = skin->animations.find(animState);
    if (it == skin->animations.end() || it->second.empty()) return;
    animTimer += dt;
    if (animTimer >= animFrameDuration) {
      animTimer = 0.0f;
      animFrame = (animFrame + 1) % it->second.size();
    }
  }

  const Texture2D *CurrentFrame() const {
    if (!skin) return nullptr;
    auto it = skin->animations.find(animState);
    if (it == skin->animations.end() || it->second.empty()) return nullptr;
    return &it->second[animFrame % it->second.size()];
  }
};

struct LevelConfig {
  int enemies = 0;
  float hp = 80.0f;
  float speed = 1.0f;
  float spawnDelay = 1.4f;
  int maxAlive = 4;
  float grenadeChance = 0.25f;
  int grenades = 3;
  bool boss = false;
  float bossHp = 700.0f;
  float bossDamage = 60.0f;
  float zombieDamage = 30.0f;
};

LevelConfig ComputeLevelConfig(int level) {
  LevelConfig cfg;
  cfg.enemies = 8 + level * 3;
  cfg.hp = 70.0f * (1.0f + 0.08f * static_cast<float>(level - 1));
  cfg.speed = 1.0f + 0.02f * static_cast<float>(level - 1);
  cfg.spawnDelay = std::max(0.45f, 1.4f - level * 0.02f);
  cfg.maxAlive = std::min(10, 4 + level / 5);
  cfg.grenadeChance = std::min(0.7f, 0.25f + level * 0.012f);
  cfg.grenades = std::min(8, 3 + level / 8);
  cfg.boss = (level % 5 == 0);
  cfg.bossHp = 700.0f * (1.0f + 0.25f * static_cast<float>(level / 5));
  cfg.zombieDamage = 30.0f + level * 2.0f;
  cfg.bossDamage = 45.0f + level * 3.0f;
  return cfg;
}

Background LoadBackground(const std::string &name, const fs::path &path) {
  Background bg;
  bg.name = name;
  if (!fs::exists(path)) return bg;
  Image img = LoadImage(path.string().c_str());
  if (!img.data) return bg;
  float scale = static_cast<float>(SCREEN_HEIGHT) / static_cast<float>(img.height);
  int scaledWidth = static_cast<int>(img.width * scale);
  if (scaledWidth < SCREEN_WIDTH) scaledWidth = SCREEN_WIDTH;
  ImageResize(&img, scaledWidth, SCREEN_HEIGHT);
  bg.texture = LoadTextureFromImage(img);
  UnloadImage(img);
  bg.width = bg.texture.width;
  bg.loaded = true;
  return bg;
}

std::vector<Background> LoadBackgrounds(const fs::path &assetRoot) {
  const std::pair<std::string, fs::path> sources[] = {
      {"City Boulevard", assetRoot / "street/PNG/City1/Bright/City1.png"},
      {"Old Town Blocks", assetRoot / "street/PNG/City2/Bright/City2.png"},
      {"Harbor District", assetRoot / "street/PNG/City3/Bright/City3.png"},
      {"Central Plaza", assetRoot / "street/PNG/City4/Bright/City4.png"},
      {"Wasteland Outskirts", assetRoot / "apocalypse/background 1/orig_big.png"},
      {"Dusty Highway", assetRoot / "apocalypse/background 2/orig_big.png"},
      {"Ruined City", assetRoot / "apocalypse/background 3/orig_big.png"},
      {"Toxic Marsh", assetRoot / "apocalypse/background 4/orig_big.png"},
  };
  std::vector<Background> result;
  for (const auto &entry : sources) {
    Background bg = LoadBackground(entry.first, entry.second);
    if (bg.loaded) result.push_back(bg);
  }
  if (result.empty()) {
    // Fallback solid background
    Image img = GenImageColor(SCREEN_WIDTH, SCREEN_HEIGHT, RAYWHITE);
    Background bg;
    bg.name = "Training Grounds";
    bg.texture = LoadTextureFromImage(img);
    bg.width = SCREEN_WIDTH;
    bg.loaded = true;
    UnloadImage(img);
    result.push_back(bg);
  }
  return result;
}

class Game {
public:
  Game() {
    assetRoot = FindAssetRoot();
    skins = LoadCharacterSkins(assetRoot);
    enemySkins = LoadEnemySkins(assetRoot);
    if (!skins.empty()) {
      player.ApplySkin(&skins[skinIndex % skins.size()]);
    }
    backgrounds = LoadBackgrounds(assetRoot);
    canvas = LoadRenderTexture(SCREEN_WIDTH, SCREEN_HEIGHT);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    InitAudio();
    CenterAimOnPlayer();
    if (!backgrounds.empty()) {
      std::uniform_int_distribution<std::size_t> dist(0, backgrounds.size() - 1);
      menuBackgroundIndex = dist(Rng());
    }
    SetMode(Mode::Menu);
    StartLevel(1, true);
  }

  void Run() {
    while (!WindowShouldClose()) {
      float dt = GetFrameTime();
      HandleGlobalShortcuts();
      switch (mode) {
        case Mode::Menu: UpdateMenu(); break;
        case Mode::Customize: UpdateCustomize(); break;
        case Mode::Settings: UpdateSettings(); break;
        case Mode::Playing: UpdatePlaying(dt); break;
        case Mode::Paused: UpdatePaused(); break;
      }
      PumpAudio();
      DrawFrame();
    }
  }

  ~Game() {
    for (auto &bg : backgrounds) {
      if (bg.loaded) UnloadTexture(bg.texture);
    }
    for (auto &skin : skins) {
      UnloadAnimations(skin.animations);
    }
    for (auto &skin : enemySkins) {
      UnloadAnimations(skin.animations);
    }
    if (canvas.id != 0) UnloadRenderTexture(canvas);
    if (menuMusic.ctxData) UnloadMusicStream(menuMusic);
    if (gameMusic.ctxData) UnloadMusicStream(gameMusic);
    if (audioReady) CloseAudioDevice();
  }

private:
  Mode mode = Mode::Menu;
  Player player{};
  std::vector<Bullet> bullets;
  std::vector<Enemy> enemies;
  std::vector<Pickup> pickups;
  std::vector<Grenade> grenades;
  std::vector<Background> backgrounds;
  RenderTexture2D canvas{};
  std::vector<CharacterSkin> skins;
  std::vector<EnemySkin> enemySkins;
  fs::path assetRoot{"assets"};
  int skinIndex = 0;

  int level = 1;
  LevelConfig cfg = ComputeLevelConfig(1);
  int levelGoal = 0;
  int levelTarget = 0;
  int levelSpawned = 0;
  int levelDefeated = 0;
  bool waitingForNext = false;
  int nextLevel = 0;
  bool bossSpawned = false;
  bool bossDefeated = false;
  double lastSpawn = 0.0;
  int score = 0;
  double waitPromptStart = 0.0;
  double levelIntroEnd = 0.0;

  float backgroundScroll = 0.0f;
  std::size_t backgroundIndex = 0;
  std::size_t menuBackgroundIndex = 0;
  Vector2 aim{SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f};
  float mouseSensitivity = 1.0f;
  bool firing = false;
  std::string message = "Survive the waves.";
  int menuIndex = 0;
  std::vector<std::string> menuItems{"Start", "Customize", "Settings"};
  // Audio
  bool audioReady = false;
  Music menuMusic{};
  Music gameMusic{};
  Music *currentMusic = nullptr;
  bool musicOn = true;
  float musicVolume = 0.5f;

  float CanvasScale() const {
    float screenW = static_cast<float>(GetScreenWidth());
    float screenH = static_cast<float>(GetScreenHeight());
    // Use a cover scale so fullscreen fills the display (will crop minimally if aspect ratios differ).
    return std::max(screenW / static_cast<float>(SCREEN_WIDTH), screenH / static_cast<float>(SCREEN_HEIGHT));
  }

  Vector2 CanvasOffset() const {
    float scale = CanvasScale();
    float screenW = static_cast<float>(GetScreenWidth());
    float screenH = static_cast<float>(GetScreenHeight());
    float offsetX = (screenW - static_cast<float>(SCREEN_WIDTH) * scale) * 0.5f;
    float offsetY = (screenH - static_cast<float>(SCREEN_HEIGHT) * scale) * 0.5f;
    return Vector2{offsetX, offsetY};
  }

  Vector2 ScreenToCanvasVec(Vector2 pos) const {
    float scale = CanvasScale();
    Vector2 off = CanvasOffset();
    return Vector2{(pos.x - off.x) / scale, (pos.y - off.y) / scale };
  }

  Vector2 CanvasToScreenVec(Vector2 pos) const {
    float scale = CanvasScale();
    Vector2 off = CanvasOffset();
    return Vector2{off.x + pos.x * scale, off.y + pos.y * scale};
  }

  void InitAudio() {
    if (audioReady) return;
    InitAudioDevice();
    audioReady = true;
    auto loadMusicSafe = [&](const fs::path &p) -> Music {
      if (fs::exists(p)) return LoadMusicStream(p.string().c_str());
      Music m{};
      return m;
    };
    fs::path musicRoot = assetRoot / "music" / "Music" / "MP3";
    menuMusic = loadMusicSafe(musicRoot / "Game_menu_theme_loopable.mp3");
    gameMusic = loadMusicSafe(musicRoot / "Battle_theme_loopable.mp3");
    ApplyVolume();
    SwitchMusicForMode();
  }

  void ApplyVolume() {
    if (!audioReady) return;
    if (menuMusic.ctxData) SetMusicVolume(menuMusic, musicVolume);
    if (gameMusic.ctxData) SetMusicVolume(gameMusic, musicVolume);
  }

  void SwitchMusicForMode() {
    if (!audioReady) return;
    Music *desired = nullptr;
    if (musicOn) {
      if (mode == Mode::Playing) {
        desired = gameMusic.ctxData ? &gameMusic : nullptr;
      } else {
        desired = menuMusic.ctxData ? &menuMusic : nullptr;
      }
    }
    if (currentMusic && currentMusic != desired) {
      StopMusicStream(*currentMusic);
    }
    currentMusic = desired;
    if (currentMusic) {
      PlayMusicStream(*currentMusic);
      ApplyVolume();
    }
  }

  void PumpAudio() {
    if (!audioReady) return;
    if (currentMusic && musicOn) {
      UpdateMusicStream(*currentMusic);
    }
  }
  void SetMode(Mode m) {
    mode = m;
    if (mode == Mode::Playing) {
      HideCursor();
    } else {
      EnableCursor();
      SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    }
    SwitchMusicForMode();
  }

  fs::path FindAssetRoot() const {
    fs::path exeDir = fs::path(GetApplicationDirectory());
    std::vector<fs::path> options = {
        fs::path("assets"),
        exeDir / "assets",
        exeDir.parent_path() / "assets",
        exeDir.parent_path().parent_path() / "assets",
    };
    for (const auto &path : options) {
      if (!path.empty() && fs::exists(path) && fs::is_directory(path)) return path;
    }
    return fs::path("assets");
  }

  void CenterAimOnPlayer() {
    Vector2 anchor = player.GunAnchor();
    aim = Vector2{anchor.x + 90.0f, anchor.y - 10.0f};
  }

  void ApplySkinToPlayer() {
    if (!skins.empty()) {
      player.ApplySkin(&skins[skinIndex % skins.size()]);
    }
  }

  void StartLevel(int lvl, bool fresh) {
    level = lvl;
    cfg = ComputeLevelConfig(level);
    levelTarget = cfg.enemies;
    levelGoal = levelTarget + (cfg.boss ? 1 : 0);
    levelSpawned = 0;
    levelDefeated = 0;
    waitingForNext = false;
    nextLevel = 0;
    lastSpawn = 0.0;
    waitPromptStart = 0.0;
    levelIntroEnd = GetTime() + 1.8;  // give player a short breather
    enemies.clear();
    pickups.clear();
    bullets.clear();
    grenades.clear();
    bossSpawned = false;
    bossDefeated = false;
    score = fresh ? 0 : score;
    if (fresh) {
      player.health = static_cast<float>(player.maxHealth);
      player.grenades = cfg.grenades;
      player.weapon = WeaponMode::Gun;
    } else {
      player.grenades = std::min(player.maxGrenades, std::max(player.grenades, cfg.grenades));
      player.weapon = WeaponMode::Gun;
    }
    message = "Level " + std::to_string(level) + "/" + std::to_string(TOTAL_LEVELS) +
              ": eliminate " + std::to_string(levelGoal) + " infected.";
    CenterAimOnPlayer();
  }

  void ApplyWeaponUpgrade() {
    player.bulletDamage = std::min(140.0f, player.bulletDamage + 8.0f);
    int prevMag = player.magSize;
    player.magSize = std::min(30, player.magSize + 2);
    player.reserveAmmo += (player.magSize - prevMag) * 3;
    player.ammoInMag = player.magSize;
    message = "Weapon upgraded!";
  }

  void SpawnEnemy(bool boss = false) {
    Enemy enemy;
    enemy.boss = boss;
    enemy.pos = Vector2{static_cast<float>(SCREEN_WIDTH) + enemy.size.x, GROUND_Y};
    if (!enemySkins.empty()) {
      enemy.skin = &enemySkins[std::uniform_int_distribution<size_t>(0, enemySkins.size() - 1)(Rng())];
      // Align hitbox to actual sprite size.
      if (enemy.skin && !enemy.skin->animations.empty()) {
        const auto &firstAnim = enemy.skin->animations.begin()->second;
        if (!firstAnim.empty()) {
          enemy.size = Vector2{static_cast<float>(firstAnim[0].width), static_cast<float>(firstAnim[0].height)};
        } else {
          enemy.size = enemy.skin->frameSize;
        }
      } else {
        enemy.size = enemy.skin->frameSize;
      }
    }
    if (boss) {
      enemy.maxHp = cfg.bossHp;
      enemy.hp = cfg.bossHp;
      enemy.speed = RandRange(60.0f, 80.0f) * (cfg.speed * 0.8f);
      enemy.damage = cfg.bossDamage;
      enemy.size = Vector2{std::max(enemy.size.x, 60.0f), std::max(enemy.size.y, 110.0f)};
    } else {
      enemy.maxHp = cfg.hp;
      enemy.hp = cfg.hp;
      enemy.speed = RandRange(60.0f, 110.0f) * cfg.speed;
      enemy.damage = cfg.zombieDamage;
    }
    enemies.push_back(enemy);
  }

  void SpawnPickups(const Vector2 &pos, bool dropGrenade) {
    pickups.push_back(MakePickup(PickupKind::Health, addVec(pos, Vector2{-15.0f, -10.0f})));
    pickups.push_back(MakePickup(PickupKind::Ammo, addVec(pos, Vector2{15.0f, 10.0f})));
    if (dropGrenade) {
      Pickup grenade = MakePickup(
          PickupKind::Grenade,
          addVec(pos, Vector2{RandRange(-12.0f, 12.0f), RandRange(-20.0f, 0.0f)}));
      grenade.payload = std::uniform_int_distribution<int>(1, 2)(Rng());
      pickups.push_back(grenade);
    }
  }

  Pickup MakePickup(PickupKind kind, const Vector2 &pos) const {
    Pickup p;
    p.kind = kind;
    p.pos = Vector2{pos.x, GROUND_Y - p.radius - 4.0f};
    p.spawnTime = GetTime();
    p.bobPhase = RandRange(0.0f, static_cast<float>(2 * PI));
    return p;
  }

  void DefeatEnemy(const Enemy &enemy) {
    bool dropGrenade = Chance(cfg.grenadeChance);
    score += enemy.boss ? 5 : 1;
    levelDefeated += 1;
    if (enemy.boss) {
      bossDefeated = true;
      pickups.push_back(MakePickup(PickupKind::Upgrade, addVec(enemy.pos, Vector2{0.0f, -20.0f})));
      message = "Boss down! Collect the upgrade.";
      dropGrenade = true;
    }
    SpawnPickups(enemy.pos, dropGrenade && !enemy.boss);
    if (levelDefeated >= levelGoal && enemies.empty()) {
      FinishLevel();
    }
  }

  void FinishLevel() {
    if (waitingForNext) return;
    if (level >= TOTAL_LEVELS) {
      message = "All 100 levels cleared! Press Enter to return to menu.";
      waitingForNext = true;
      nextLevel = 0;
      waitPromptStart = GetTime();
    } else {
      waitingForNext = true;
      nextLevel = level + 1;
      message = "Level cleared! Press Enter for level " + std::to_string(nextLevel) + ".";
      waitPromptStart = GetTime();
    }
  }

  void RestartRun() {
    player = Player{};
    ApplySkinToPlayer();
    backgrounds = LoadBackgrounds(assetRoot);
    StartLevel(1, true);
    mode = Mode::Playing;
    firing = false;
    message = "Back in action.";
  }

  void HandleGlobalShortcuts() {
    if (IsKeyPressed(KEY_F11)) {
      ToggleFullscreenAndCursor();
    }
    // Allow jumping back to menu from any non-playing mode
    if ((mode == Mode::Customize || mode == Mode::Settings) && IsKeyPressed(KEY_ESCAPE)) {
      SetMode(Mode::Menu);
    }
  }

  void ToggleFullscreenAndCursor() {
    bool wasFullscreen = IsWindowFullscreen();
    ToggleFullscreen();
    bool nowFullscreen = IsWindowFullscreen();
    if (nowFullscreen && !wasFullscreen) {
      int monitor = GetCurrentMonitor();
      int mw = GetMonitorWidth(monitor);
      int mh = GetMonitorHeight(monitor);
      if (mw > 0 && mh > 0) {
        SetWindowSize(mw, mh);
        SetWindowPosition(0, 0);
      }
    } else if (wasFullscreen && !nowFullscreen) {
      SetWindowSize(SCREEN_WIDTH, SCREEN_HEIGHT);
      SetWindowPosition((GetMonitorWidth(0) - SCREEN_WIDTH) / 2, (GetMonitorHeight(0) - SCREEN_HEIGHT) / 2);
    }
    if (mode == Mode::Playing) {
      HideCursor();
    } else {
      EnableCursor();
      SetMouseCursor(MOUSE_CURSOR_DEFAULT);
      ShowCursor();
    }
    SwitchMusicForMode();
  }

  void UpdateMenu() {
    firing = false;
    EnableCursor();  // show + release
    ShowCursor();
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
    int total = static_cast<int>(menuItems.size());
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) menuIndex = (menuIndex + 1) % total;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) menuIndex = (menuIndex + total - 1) % total;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
      ActivateMenuSelection();
    }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
      backgroundIndex = (backgroundIndex + 1) % backgrounds.size();
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
      backgroundIndex = (backgroundIndex + backgrounds.size() - 1) % backgrounds.size();
    }
    if (IsKeyPressed(KEY_R)) {
      RestartRun();
    }
  }

  void UpdateCustomize() {
    EnableCursor();
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      skinIndex = (skinIndex + 1) % std::max(1, static_cast<int>(skins.size()));
      ApplySkinToPlayer();
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      skinIndex = (skinIndex + std::max(1, static_cast<int>(skins.size())) - 1) %
                  std::max(1, static_cast<int>(skins.size()));
      ApplySkinToPlayer();
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
      SetMode(Mode::Menu);
    }
  }

  void UpdateSettings() {
    EnableCursor();
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
      mouseSensitivity = clampf(mouseSensitivity - 0.1f, 0.4f, 2.5f);
    }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
      mouseSensitivity = clampf(mouseSensitivity + 0.1f, 0.4f, 2.5f);
    }
    if (IsKeyPressed(KEY_M)) {
      musicOn = !musicOn;
      SwitchMusicForMode();
    }
    if (IsKeyPressed(KEY_COMMA) || IsKeyPressed(KEY_MINUS)) {
      musicVolume = clampf(musicVolume - 0.05f, 0.0f, 1.0f);
      ApplyVolume();
    }
    if (IsKeyPressed(KEY_PERIOD) || IsKeyPressed(KEY_EQUAL)) {
      musicVolume = clampf(musicVolume + 0.05f, 0.0f, 1.0f);
      ApplyVolume();
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
      SetMode(Mode::Menu);
    }
  }

  void ActivateMenuSelection() {
    if (menuItems.empty()) return;
    const std::string &choice = menuItems[menuIndex % menuItems.size()];
    if (choice == "Start") {
      StartLevel(1, true);
      SetMode(Mode::Playing);
    } else if (choice == "Customize") {
      // Placeholder: cycle skins
      skinIndex = (skinIndex + 1) % std::max(1, static_cast<int>(skins.size()));
      ApplySkinToPlayer();
      message = "Next skin selected.";
    } else if (choice == "Settings") {
      message = "Adjust sensitivity with O/P. F11 fullscreen.";
    }
  }

  void UpdatePaused() {
    firing = false;
    EnableCursor();  // show + release
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER)) {
      SetMode(Mode::Playing);
    }
    if (IsKeyPressed(KEY_M)) {
      SetMode(Mode::Menu);
    }
  }

  void UpdatePlaying(float dt) {
    HideCursor();
    double now = GetTime();
    Vector2 delta = GetMouseDelta();
    aim.x = clampf(aim.x + delta.x * mouseSensitivity, 0.0f, static_cast<float>(SCREEN_WIDTH));
    aim.y = clampf(aim.y + delta.y * mouseSensitivity, 0.0f, static_cast<float>(SCREEN_HEIGHT));
    // keep the OS cursor inside the window to prevent it from escaping to other apps
    if (IsCursorHidden()) {
      Vector2 desiredScreen = CanvasToScreenVec(aim);
      float screenW = static_cast<float>(GetScreenWidth());
      float screenH = static_cast<float>(GetScreenHeight());
      desiredScreen.x = clampf(desiredScreen.x, 1.0f, screenW - 2.0f);
      desiredScreen.y = clampf(desiredScreen.y, 1.0f, screenH - 2.0f);
      SetMousePosition(static_cast<int>(desiredScreen.x), static_cast<int>(desiredScreen.y));
    }

    if (waitingForNext) {
      bool advanceKey = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
      bool autoAdvance = (nextLevel > 0) && (GetTime() - waitPromptStart > 1.2);
      if (advanceKey || autoAdvance) {
        if (nextLevel > 0) {
          StartLevel(nextLevel, false);
        } else {
          SetMode(Mode::Menu);
          RestartRun();
        }
        return;
      }
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
      mode = Mode::Paused;
      return;
    }
    if (IsKeyPressed(KEY_ONE)) {
      player.weapon = WeaponMode::Gun;
      firing = false;
    }
    if (IsKeyPressed(KEY_TWO)) {
      player.weapon = WeaponMode::Grenade;
      firing = false;
    }
    if (IsKeyPressed(KEY_R)) {
      if (player.alive) {
        if (player.StartReload(now)) {
          message = "Reloading...";
        } else if (player.reserveAmmo <= 0) {
          message = "Out of ammo!";
        }
      } else {
        RestartRun();
      }
    }
    if (IsKeyPressed(KEY_P)) {
      mouseSensitivity = clampf(mouseSensitivity + 0.1f, 0.4f, 2.5f);
    }
    if (IsKeyPressed(KEY_O)) {
      mouseSensitivity = clampf(mouseSensitivity - 0.1f, 0.4f, 2.5f);
    }

    // Movement
    int axis = 0;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) axis -= 1;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) axis += 1;
    bool running = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    float targetSpeed = running ? player.runSpeed : player.walkSpeed;
    player.vx = static_cast<float>(axis) * targetSpeed;
    if (axis != 0) player.facing = (axis > 0) ? 1 : -1;

    bool jumpPressed = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_W) || IsKeyDown(KEY_UP);
    if (jumpPressed && !player.jumpHeld && player.onGround) {
      player.vy = -player.jumpStrength;
      player.onGround = false;
    }
    player.jumpHeld = jumpPressed;

    player.vy += player.gravity * dt;
    player.pos.x += player.vx * dt;
    player.pos.y += player.vy * dt;
    float minX = player.size.x / 2.0f;
    float maxX = static_cast<float>(SCREEN_WIDTH) - player.size.x / 2.0f;
    player.pos.x = clampf(player.pos.x, minX, maxX);
    float groundCenter = GROUND_Y - player.size.y / 2.0f;
    if (player.pos.y >= groundCenter) {
      player.pos.y = groundCenter;
      player.vy = 0.0f;
      player.onGround = true;
    }

    player.UpdateAnimation(dt);

    player.FinishReload(now);
    if (!player.reloading && player.alive && message == "Reloading...") {
      message.clear();
    }

    if (player.alive && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && player.weapon == WeaponMode::Gun))) {
      if (player.weapon == WeaponMode::Grenade) {
        auto grenade = player.Throw(now, aim);
        if (grenade) {
          grenades.push_back(*grenade);
        } else {
          message = (player.grenades <= 0) ? "No grenades!" : "Grenade not ready!";
        }
      } else {
        firing = true;
      }
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && player.weapon == WeaponMode::Gun) {
      firing = false;
    }
    if (player.alive && firing && player.weapon == WeaponMode::Gun) {
      auto bullet = player.Shoot(now, aim);
      if (bullet) bullets.push_back(*bullet);
    }

    // Enemy spawning
    if (!waitingForNext && now >= levelIntroEnd && player.alive && levelSpawned < levelTarget &&
        static_cast<int>(enemies.size()) < cfg.maxAlive && (now - lastSpawn) > cfg.spawnDelay) {
      SpawnEnemy(false);
      levelSpawned += 1;
      lastSpawn = now;
    }
    if (cfg.boss && levelSpawned >= levelTarget && !bossSpawned && !waitingForNext && player.alive && enemies.empty()) {
      SpawnEnemy(true);
      bossSpawned = true;
    }

    for (auto it = bullets.begin(); it != bullets.end();) {
      it->Update(dt);
      if (!it->Alive()) {
        it = bullets.erase(it);
      } else {
        ++it;
      }
    }

    for (auto enemyIt = enemies.begin(); enemyIt != enemies.end();) {
      enemyIt->Update(dt);
      if (enemyIt->Rect().x + enemyIt->Rect().width < 0) {
        enemyIt = enemies.erase(enemyIt);
        continue;
      }
      if (CheckCollisionRecs(enemyIt->Rect(), player.Rect())) {
        player.TakeDamage(enemyIt->damage * dt);
        message = "Taking damage!";
      }
      bool removed = false;
      for (auto bulletIt = bullets.begin(); bulletIt != bullets.end();) {
        if (CheckCollisionPointRec(bulletIt->pos, enemyIt->Rect())) {
          float damage = player.bulletDamage;
          float headLine = enemyIt->Rect().y + enemyIt->Rect().height * 0.25f;
          if (bulletIt->pos.y <= headLine) {
            if (enemyIt->boss) {
              enemyIt->hp -= damage * 2.5f;
              message = "Boss headshot!";
            } else {
              enemyIt->hp = 0.0f;
            }
          } else {
            enemyIt->hp -= damage;
          }
          bulletIt = bullets.erase(bulletIt);
          if (enemyIt->hp <= 0.0f) {
            DefeatEnemy(*enemyIt);
            enemyIt = enemies.erase(enemyIt);
            removed = true;
          }
          break;
        } else {
          ++bulletIt;
        }
      }
      if (!removed) {
        ++enemyIt;
      }
    }

    for (auto it = pickups.begin(); it != pickups.end();) {
      it->Update(dt);
      if (!it->Alive(now)) {
        it = pickups.erase(it);
        continue;
      }
      if (CheckCollisionRecs(it->Rect(), player.Rect())) {
        switch (it->kind) {
          case PickupKind::Health: player.Heal(25.0f); break;
          case PickupKind::Ammo:
            player.reserveAmmo += player.magSize;
            if (player.ammoInMag == 0) player.StartReload(now);
            break;
          case PickupKind::Grenade:
            player.grenades = std::min(player.maxGrenades, player.grenades + std::max(1, it->payload));
            message = "Grenades replenished!";
            break;
          case PickupKind::Upgrade: ApplyWeaponUpgrade(); break;
        }
        it = pickups.erase(it);
      } else {
        ++it;
      }
    }

    if (!player.alive && message != "You fell. Press R to restart.") {
      message = "You fell. Press R to restart.";
    }

    for (auto it = grenades.begin(); it != grenades.end();) {
      it->Update(dt);
      if (it->exploded) {
        HandleGrenadeExplosion(*it);
        it = grenades.erase(it);
      } else {
        ++it;
      }
    }

    // Safety: if all enemies are gone and target defeated, advance.
    if (!waitingForNext && levelDefeated >= levelGoal && enemies.empty()) {
      FinishLevel();
    }
  }

  void HandleGrenadeExplosion(const Grenade &g) {
    for (auto enemyIt = enemies.begin(); enemyIt != enemies.end();) {
      float dx = enemyIt->pos.x - g.pos.x;
      float dy = enemyIt->pos.y - g.pos.y;
      float dist = std::sqrt(dx * dx + dy * dy);
      if (dist <= g.radius) {
        float factor = 1.0f - dist / g.radius;
        enemyIt->hp -= g.damage * factor;
        if (enemyIt->hp <= 0.0f) {
          DefeatEnemy(*enemyIt);
          enemyIt = enemies.erase(enemyIt);
          continue;
        }
      }
      ++enemyIt;
    }
  }

  void DrawBackground(float scroll) const {
    if (backgrounds.empty() || !backgrounds[backgroundIndex].loaded) {
      ClearBackground(RAYWHITE);
      return;
    }
    const Background &bg = backgrounds[backgroundIndex];
    float offset = std::fmod(scroll, static_cast<float>(bg.width));
    float x = -offset;
    while (x < SCREEN_WIDTH) {
      Rectangle src{0, 0, static_cast<float>(bg.texture.width), static_cast<float>(bg.texture.height)};
      Rectangle dst{x, 0, static_cast<float>(bg.width), static_cast<float>(SCREEN_HEIGHT)};
      DrawTexturePro(bg.texture, src, dst, Vector2{0, 0}, 0.0f, WHITE);
      x += static_cast<float>(bg.width);
    }
    DrawLine(0, static_cast<int>(GROUND_Y), SCREEN_WIDTH, static_cast<int>(GROUND_Y), BLACK);
  }

  void DrawHud() const {
    Color color{20, 20, 20, 255};
    int y = 16;
    DrawText(TextFormat("Health: %d/%d", static_cast<int>(player.health), player.maxHealth), 20, y, 20, color);
    y += 28;
    DrawText(TextFormat("Ammo: %d/%d", player.ammoInMag, player.reserveAmmo), 20, y, 20, color);
    y += 28;
    DrawText(TextFormat("Score: %d", score), 20, y, 20, color);
    y += 28;
    DrawText(TextFormat("Weapon: %s", player.weapon == WeaponMode::Grenade ? "Grenade" : "Rifle"), 20, y, 20, color);
    y += 28;
    DrawText(TextFormat("Grenades: %d", player.grenades), 20, y, 20, color);

    int rightX = SCREEN_WIDTH - 20;
    std::string mapLabel = backgrounds.empty() ? "Unknown" : backgrounds[backgroundIndex].name;
    std::string mapText = "Map: " + mapLabel;
    DrawText(mapText.c_str(), rightX - MeasureText(mapText.c_str(), 20), 16, 20, color);

    std::string levelText = TextFormat("Level: %d/%d", level, TOTAL_LEVELS);
    DrawText(levelText.c_str(), rightX - MeasureText(levelText.c_str(), 20), 44, 20, color);

    std::string remainingText = TextFormat("Remaining: %d", std::max(0, levelGoal - levelDefeated));
    DrawText(remainingText.c_str(), rightX - MeasureText(remainingText.c_str(), 20), 72, 20, color);

    if (!message.empty()) {
      int textW = MeasureText(message.c_str(), 24);
      DrawText(message.c_str(), SCREEN_WIDTH / 2 - textW / 2, 40, 24, color);
    }
    if (GetTime() < levelIntroEnd && mode == Mode::Playing) {
      std::string intro = "Level " + std::to_string(level) + " starting...";
      int textW = MeasureText(intro.c_str(), 26);
      DrawText(intro.c_str(), SCREEN_WIDTH / 2 - textW / 2, SCREEN_HEIGHT / 2 - 20, 26, color);
    }
  }

  void DrawMenuUi() const {
    // Draw a random background for the menu
    if (!backgrounds.empty() && backgrounds[menuBackgroundIndex].loaded) {
      const Background &bg = backgrounds[menuBackgroundIndex];
      float offset = 0.0f;
      float x = -offset;
      while (x < SCREEN_WIDTH) {
        Rectangle src{0, 0, static_cast<float>(bg.texture.width), static_cast<float>(bg.texture.height)};
        Rectangle dst{x, 0, static_cast<float>(bg.width), static_cast<float>(SCREEN_HEIGHT)};
        DrawTexturePro(bg.texture, src, dst, Vector2{0, 0}, 0.0f, WHITE);
        x += static_cast<float>(bg.width);
      }
    } else {
      ClearBackground(RAYWHITE);
    }
    const char *title = "The Gun Man (C++)";
    int titleW = MeasureText(title, 38);
    DrawText(title, SCREEN_WIDTH / 2 - titleW / 2, 70, 38, BLACK);

    // Map selection highlight
    std::string mapLabel = "Map: " + (backgrounds.empty() ? std::string("Unknown") : backgrounds[backgroundIndex].name);
    DrawText(mapLabel.c_str(), SCREEN_WIDTH / 2 - MeasureText(mapLabel.c_str(), 24) / 2, 120, 24, Color{30, 30, 30, 255});
    std::string mapHint = "Left/Right to change map";
    DrawText(mapHint.c_str(), SCREEN_WIDTH / 2 - MeasureText(mapHint.c_str(), 16) / 2, 146, 16, Color{60, 60, 60, 255});

    // Menu options
    int startY = 200;
    int spacing = 56;
    int buttonW = 260;
    int buttonH = 40;
    for (int i = 0; i < static_cast<int>(menuItems.size()); ++i) {
      const std::string &label = menuItems[i];
      bool active = (i == menuIndex);
      Color textColor = active ? Color{10, 10, 10, 255} : Color{80, 80, 80, 255};
      Rectangle rect{SCREEN_WIDTH / 2.0f - buttonW / 2.0f, static_cast<float>(startY + i * spacing), static_cast<float>(buttonW), static_cast<float>(buttonH)};
      DrawRectangleRec(rect, Color{235, 235, 235, 255});
      DrawRectangleLinesEx(rect, 2, active ? Color{20, 20, 20, 255} : Color{150, 150, 150, 255});
      int w = MeasureText(label.c_str(), 24);
      DrawText(label.c_str(), SCREEN_WIDTH / 2 - w / 2, static_cast<int>(rect.y + (buttonH - 24) / 2), 24, textColor);
    }

    DrawText("Enter/Space to select, F11 fullscreen", SCREEN_WIDTH / 2 - 190, SCREEN_HEIGHT - 90, 16, Color{60, 60, 60, 255});
    DrawText("In-game: Esc pause, R restart, 1/2 switch weapons", SCREEN_WIDTH / 2 - 210, SCREEN_HEIGHT - 68, 16,
             Color{60, 60, 60, 255});
  }

  void DrawPausedUi() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Color{0, 0, 0, 160});
    const char *title = "Paused";
    DrawText(title, SCREEN_WIDTH / 2 - MeasureText(title, 32) / 2, SCREEN_HEIGHT / 2 - 80, 32, WHITE);
    DrawText("Enter/Esc to resume | M to menu", SCREEN_WIDTH / 2 - 170, SCREEN_HEIGHT / 2 - 32, 20, WHITE);
  }

  void DrawFrame() {
    float baseScroll = (mode == Mode::Playing || mode == Mode::Paused) ? (player.vx * 0.4f + 20.0f) : 20.0f;
    backgroundScroll += baseScroll * GetFrameTime();

    BeginTextureMode(canvas);
    ClearBackground(RAYWHITE);
    if (mode == Mode::Menu) {
      DrawMenuUi();
    } else if (mode == Mode::Customize) {
      DrawCustomizeUi();
    } else if (mode == Mode::Settings) {
      DrawSettingsUi();
    } else {
      DrawBackground(backgroundScroll);
      for (const auto &pickup : pickups) pickup.Draw(GetTime());
      for (const auto &enemy : enemies) enemy.Draw();
      for (const auto &bullet : bullets) bullet.Draw();
      for (const auto &grenade : grenades) grenade.Draw();
      DrawPlayer();
      DrawCrosshair();
      DrawHud();
      if (mode == Mode::Paused) {
        DrawPausedUi();
      }
    }
    EndTextureMode();

    BeginDrawing();
    ClearBackground(BLACK);
    float scale = CanvasScale();
    Vector2 offset = CanvasOffset();
    Rectangle src{0, 0, static_cast<float>(canvas.texture.width), -static_cast<float>(canvas.texture.height)};
    Rectangle dst{offset.x, offset.y, static_cast<float>(SCREEN_WIDTH) * scale, static_cast<float>(SCREEN_HEIGHT) * scale};
    DrawTexturePro(canvas.texture, src, dst, Vector2{0, 0}, 0.0f, WHITE);
    EndDrawing();
  }

  void DrawPlayer() const {
    const Texture2D *frame = player.CurrentFrame();
    if (frame && frame->id != 0) {
      Rectangle src{0, 0, static_cast<float>(frame->width), static_cast<float>(frame->height)};
      Rectangle dst{player.pos.x, player.pos.y, static_cast<float>(frame->width), static_cast<float>(frame->height)};
      if (player.facing < 0) src.width = -src.width;
      DrawTexturePro(*frame, src, dst, Vector2{frame->width / 2.0f, frame->height / 2.0f}, 0.0f, WHITE);
    } else {
      Color color = player.alive ? Color{40, 180, 255, 255} : Color{90, 90, 90, 255};
      DrawRectangleRec(player.Rect(), color);
    }
  }

  void DrawCrosshair() const {
    DrawCircleLines(static_cast<int>(aim.x), static_cast<int>(aim.y), 10, BLACK);
    DrawLine(aim.x - 12, aim.y, aim.x + 12, aim.y, BLACK);
    DrawLine(aim.x, aim.y - 12, aim.x, aim.y + 12, BLACK);
  }

  void DrawCustomizeUi() const {
    ClearBackground(RAYWHITE);
    const char *title = "Customize Loadout";
    int titleW = MeasureText(title, 32);
    DrawText(title, SCREEN_WIDTH / 2 - titleW / 2, 80, 32, BLACK);
    std::string skinName = skins.empty() ? "No skins" : skins[skinIndex % skins.size()].name;
    int nameW = MeasureText(skinName.c_str(), 26);
    DrawText(skinName.c_str(), SCREEN_WIDTH / 2 - nameW / 2, 140, 26, Color{20, 20, 20, 255});
    DrawText("Left/Right or mouse to cycle. Enter/Esc to return.", SCREEN_WIDTH / 2 - 220, SCREEN_HEIGHT - 80, 18,
             Color{60, 60, 60, 255});
  }

  void DrawSettingsUi() const {
    ClearBackground(RAYWHITE);
    const char *title = "Settings";
    int titleW = MeasureText(title, 32);
    DrawText(title, SCREEN_WIDTH / 2 - titleW / 2, 80, 32, BLACK);
    std::string sens = "Mouse sensitivity: " + std::to_string(mouseSensitivity);
    DrawText(sens.c_str(), SCREEN_WIDTH / 2 - MeasureText(sens.c_str(), 24) / 2, 140, 24, Color{20, 20, 20, 255});
    std::string musicLine = std::string("Music: ") + (musicOn ? "On" : "Off") + " (M to toggle)";
    DrawText(musicLine.c_str(), SCREEN_WIDTH / 2 - MeasureText(musicLine.c_str(), 24) / 2, 180, 24, Color{20, 20, 20, 255});
    std::string volume = "Music volume: " + std::to_string(static_cast<int>(musicVolume * 100)) + "% (</> to change)";
    DrawText(volume.c_str(), SCREEN_WIDTH / 2 - MeasureText(volume.c_str(), 24) / 2, 220, 24, Color{20, 20, 20, 255});
    DrawText("Left/Right adjust sensitivity. Enter/Esc to return.", SCREEN_WIDTH / 2 - 240, SCREEN_HEIGHT - 80, 18,
             Color{60, 60, 60, 255});
  }
};

int main() {
  SetConfigFlags(FLAG_WINDOW_RESIZABLE);
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "The Gun Man (C++)");
  SetTargetFPS(TARGET_FPS);
  Game game;
  game.Run();
  CloseWindow();
  return 0;
}
