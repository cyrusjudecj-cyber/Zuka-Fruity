#include "Game.hpp"
#include <algorithm>
#include <cmath>

namespace zuma
{
    namespace
    {
        // Candy-crush style praise for consecutive scoring shots.
        std::string streakBannerLabel(int streak)
        {
            if (streak >= 10) return "SUGAR CRUSH!";
            switch (streak)
            {
            case 2: return "NICE!";
            case 3: return "GREAT!";
            case 4: return "SUPERB!";
            case 5: return "SWEET!";
            case 6: return "TASTY!";
            case 7: return "DELICIOUS!";
            case 8: return "DIVINE!";
            case 9: return "SPECTACULAR!";
            default: return "";
            }
        }

        sf::Color streakBannerColor(int streak)
        {
            if (streak >= 10) return sf::Color(255, 96, 190);
            if (streak >= 8) return sf::Color(255, 128, 88);
            if (streak >= 6) return sf::Color(255, 168, 64);
            return HUD_GOLD_ACCENT;
        }

        /// Fills a rectangle with a four-corner gradient (panels, buttons, vignette edges).
        void drawQuadGradient(sf::RenderTarget& target, sf::FloatRect r,
                              sf::Color tl, sf::Color tr, sf::Color br, sf::Color bl)
        {
            const sf::Vector2f p0{ r.position.x, r.position.y };
            const sf::Vector2f p1{ r.position.x + r.size.x, r.position.y };
            const sf::Vector2f p2{ r.position.x + r.size.x, r.position.y + r.size.y };
            const sf::Vector2f p3{ r.position.x, r.position.y + r.size.y };

            sf::VertexArray quad(sf::PrimitiveType::Triangles, 6);
            quad[0] = sf::Vertex{ p0, tl };
            quad[1] = sf::Vertex{ p1, tr };
            quad[2] = sf::Vertex{ p2, br };
            quad[3] = sf::Vertex{ p0, tl };
            quad[4] = sf::Vertex{ p2, br };
            quad[5] = sf::Vertex{ p3, bl };
            target.draw(quad);
        }
    }

    Game::Game()
    {
        createWindow(false);
        m_assets.loadAll();
        m_audio.init();
        m_audio.startMusic();
        loadLevel(0);
    }

    void Game::createWindow(bool fullscreen)
    {
        m_isFullscreen = fullscreen;
        if (m_isFullscreen)
        {
            m_window.create(sf::VideoMode::getDesktopMode(),
                            "Zuka Fruity - SFML 3.1.0",
                            sf::State::Fullscreen);
        }
        else
        {
            m_window.create(sf::VideoMode({ WINDOW_WIDTH, WINDOW_HEIGHT }),
                            "Zuka Fruity - SFML 3.1.0",
                            sf::Style::Titlebar | sf::Style::Close);
        }

        // VSync gives even frame pacing (setFramerateLimit paces with sleep, which stutters).
        // The high limit is only a backstop for displays where VSync is unavailable.
        m_window.setVerticalSyncEnabled(true);
        m_window.setFramerateLimit(240);
        updateBaseView();
    }

    void Game::toggleFullscreen()
    {
        createWindow(!m_isFullscreen);
    }

    void Game::updateBaseView()
    {
        const float w = static_cast<float>(WINDOW_WIDTH);
        const float h = static_cast<float>(WINDOW_HEIGHT);
        m_baseView = sf::View(sf::FloatRect({ 0.f, 0.f }, { w, h }));

        const sf::Vector2u winSize = m_window.getSize();
        if (winSize.x == 0 || winSize.y == 0)
            return;

        const float winRatio = static_cast<float>(winSize.x) / static_cast<float>(winSize.y);
        const float targetRatio = w / h;

        sf::FloatRect viewport({ 0.f, 0.f }, { 1.f, 1.f });
        if (winRatio > targetRatio)
        {
            const float vpW = targetRatio / winRatio;
            viewport = sf::FloatRect({ (1.f - vpW) * 0.5f, 0.f }, { vpW, 1.f });
        }
        else if (winRatio < targetRatio)
        {
            const float vpH = winRatio / targetRatio;
            viewport = sf::FloatRect({ 0.f, (1.f - vpH) * 0.5f }, { 1.f, vpH });
        }

        m_baseView.setViewport(viewport);
    }

    void Game::startNewRun(std::size_t startLevelIndex)
    {
        m_runStartLevel = startLevelIndex;
        m_score = 0;
        m_bestCombo = 1;
        m_shotStreak = 0;
        m_bestShotStreak = 0;
        m_shotLeftField = false;
        m_lives = MAX_LIVES;
        loadLevel(startLevelIndex);
        m_state = State::Playing;
    }

    /// Whole-run completion: 0 at the first stage of the run, 1 once the last stage is cleared.
    float Game::runProgress() const
    {
        if (m_state == State::Victory)
            return 1.f;

        const auto& levels = getAllLevels();
        const std::size_t start = std::min(m_runStartLevel, levels.size() - 1);
        const std::size_t stagesInRun = std::max<std::size_t>(1, levels.size() - start);
        const std::size_t stagesCleared = m_levelIndex > start ? m_levelIndex - start : 0;
        const float stageProgress = (m_state == State::LevelClear) ? 1.f : m_chain.resolvedRatio();

        return std::clamp((static_cast<float>(stagesCleared) + stageProgress) /
                              static_cast<float>(stagesInRun),
                          0.f, 1.f);
    }

    void Game::loadLevel(std::size_t index)
    {
        const auto& levels = getAllLevels();
        m_levelIndex = index % levels.size();
        const LevelConfig& cfg = levels[m_levelIndex];

        buildLevelPath(cfg, m_path);
        m_chain.init(m_path, cfg);
        m_frog.reset(cfg.frogPos, cfg.numColors);
        m_effects.clear();
        m_projectiles.clear();
        m_shotStreak = 0;
        m_shotLeftField = false;
    }

    void Game::run()
    {
        sf::Clock clock;
        while (m_window.isOpen())
        {
            const float dt = std::min(clock.restart().asSeconds(), 0.05f);
            m_elapsedSec += dt;

            handleEvents();
            update(dt);
            render();
        }
    }

    std::vector<Game::UiButton> Game::buildActiveMenuButtons()
    {
        std::vector<UiButton> buttons;
        const std::string displayLabel = m_isFullscreen ? "DISPLAY: FULLSCREEN" : "DISPLAY: WINDOWED";
        const std::string audioLabel   = m_audio.isMuted() ? "AUDIO: MUTED" : "AUDIO: ON";

        if (m_state == State::Title)
        {
            const float cx = static_cast<float>(WINDOW_WIDTH) * 0.5f;
            const float bw = 340.f;
            const float bh = 46.f;
            const float left = cx - bw * 0.5f;

            buttons.push_back({ { { left, 318.f }, { bw, bh } }, "PLAY GAME", [this]() { startNewRun(0); }, true });
            buttons.push_back({ { { left, 374.f }, { bw, bh } }, "SELECT STAGE", [this]() { m_state = State::StageSelect; }, false });
            buttons.push_back({ { { left, 430.f }, { bw, bh } }, displayLabel, [this]() { toggleFullscreen(); }, false });
            buttons.push_back({ { { left, 486.f }, { bw, bh } }, audioLabel, [this]() { m_audio.toggleMuted(); }, false });
            buttons.push_back({ { { left, 542.f }, { bw, bh } }, "QUIT", [this]() { m_window.close(); }, false });
        }
        else if (m_state == State::StageSelect)
        {
            const auto& levels = getAllLevels();
            const float cx = static_cast<float>(WINDOW_WIDTH) * 0.5f;
            const float bw = 460.f;
            const float bh = 54.f;
            const float left = cx - bw * 0.5f;

            for (std::size_t i = 0; i < levels.size(); ++i)
            {
                const std::string lbl = std::to_string(i + 1) + ". " + levels[i].name +
                                        "  (" + std::to_string(levels[i].numColors) + " COLORS)";
                const float y = 216.f + static_cast<float>(i) * 66.f;
                buttons.push_back({
                    { { left, y }, { bw, bh } },
                    lbl,
                    [this, i]() { startNewRun(i); },
                    i == 0
                });
            }

            buttons.push_back({
                { { cx - 150.f, 566.f }, { 300.f, 48.f } },
                "BACK TO MENU",
                [this]() { m_state = State::Title; },
                false
            });
        }
        else
        {
            const float cx = PLAYFIELD_WIDTH * 0.5f;
            const float bw = 310.f;
            const float bh = 46.f;
            const float left = cx - bw * 0.5f;

            if (m_state == State::Paused)
            {
                const float pbh = 42.f;
                buttons.push_back({ { { left, 276.f }, { bw, pbh } }, "RESUME", [this]() { m_state = State::Playing; }, true });
                buttons.push_back({ { { left, 328.f }, { bw, pbh } }, displayLabel, [this]() { toggleFullscreen(); }, false });
                buttons.push_back({ { { left, 380.f }, { bw, pbh } }, audioLabel, [this]() { m_audio.toggleMuted(); }, false });
                buttons.push_back({ { { left, 432.f }, { bw, pbh } }, "RESTART STAGE", [this]() { loadLevel(m_levelIndex); m_state = State::Playing; }, false });
                buttons.push_back({ { { left, 484.f }, { bw, pbh } }, "MAIN MENU", [this]() { m_state = State::Title; }, false });
            }
            else if (m_state == State::LifeLost)
            {
                buttons.push_back({ { { left, 366.f }, { bw, bh } }, "RETRY STAGE", [this]() { loadLevel(m_levelIndex); m_state = State::Playing; }, true });
                buttons.push_back({ { { left, 426.f }, { bw, bh } }, "MAIN MENU", [this]() { m_state = State::Title; }, false });
            }
            else if (m_state == State::LevelClear)
            {
                const auto& levels = getAllLevels();
                const bool hasNext = (m_levelIndex + 1 < levels.size());
                buttons.push_back({
                    { { left, 366.f }, { bw, bh } },
                    hasNext ? "NEXT STAGE" : "FINISH",
                    [this, hasNext]()
                    {
                        if (hasNext)
                        {
                            loadLevel(m_levelIndex + 1);
                            m_state = State::Playing;
                        }
                        else
                        {
                            m_state = State::Victory;
                        }
                    },
                    true
                });
                buttons.push_back({ { { left, 426.f }, { bw, bh } }, "MAIN MENU", [this]() { m_state = State::Title; }, false });
            }
            else if (m_state == State::GameOver || m_state == State::Victory)
            {
                buttons.push_back({ { { left, 366.f }, { bw, bh } }, "PLAY AGAIN", [this]() { startNewRun(0); }, true });
                buttons.push_back({ { { left, 426.f }, { bw, bh } }, "MAIN MENU", [this]() { m_state = State::Title; }, false });
            }
        }

        return buttons;
    }

    std::vector<Game::UiButton> Game::buildHudButtons()
    {
        const float fullW = HUD_PANEL_WIDTH - 48.f;
        const float halfW = (fullW - 8.f) * 0.5f;
        const float left = HUD_PANEL_X + 28.f;
        return {
            { { { left, 616.f }, { halfW, 38.f } }, m_isFullscreen ? "WINDOWED" : "FULLSCREEN", [this]() { toggleFullscreen(); }, false },
            { { { left + halfW + 8.f, 616.f }, { halfW, 38.f } }, m_audio.isMuted() ? "SOUND: OFF" : "SOUND: ON", [this]() { m_audio.toggleMuted(); }, false },
            { { { left, 662.f }, { fullW, 38.f } }, "MENU / PAUSE [ESC]", [this]() { m_state = State::Paused; }, false }
        };
    }

    bool Game::tryClickButtons(const std::vector<UiButton>& buttons, sf::Vector2f worldPos)
    {
        for (const auto& btn : buttons)
        {
            if (btn.bounds.contains(worldPos))
            {
                if (btn.onClick)
                    btn.onClick();
                m_audio.playSfx(Sfx::UiClick);
                return true;
            }
        }
        return false;
    }

    void Game::handleEvents()
    {
        while (const auto event = m_window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                m_window.close();
                return;
            }

            if (event->is<sf::Event::Resized>())
            {
                updateBaseView();
            }

            if (const auto* moved = event->getIf<sf::Event::MouseMoved>())
            {
                m_mouseWorldPos = m_window.mapPixelToCoords(moved->position, m_baseView);
                if (m_state == State::Playing)
                    m_frog.aimAt(m_mouseWorldPos);
            }

            if (const auto* mouseBtn = event->getIf<sf::Event::MouseButtonPressed>())
            {
                m_mouseWorldPos = m_window.mapPixelToCoords(mouseBtn->position, m_baseView);
                if (m_state == State::Playing)
                {
                    if (mouseBtn->button == sf::Mouse::Button::Left)
                    {
                        if (m_mouseWorldPos.x >= HUD_PANEL_X)
                        {
                            tryClickButtons(buildHudButtons(), m_mouseWorldPos);
                        }
                        else
                        {
                            m_frog.aimAt(m_mouseWorldPos);
                            m_frog.beginDraw();
                        }
                    }
                    else if (mouseBtn->button == sf::Mouse::Button::Right)
                    {
                        m_frog.swapColors();
                        m_audio.playSfx(Sfx::Swap);
                    }
                }
                else if (mouseBtn->button == sf::Mouse::Button::Left)
                {
                    tryClickButtons(buildActiveMenuButtons(), m_mouseWorldPos);
                }
            }

            if (const auto* mouseRel = event->getIf<sf::Event::MouseButtonReleased>())
            {
                m_mouseWorldPos = m_window.mapPixelToCoords(mouseRel->position, m_baseView);
                if (m_state == State::Playing && mouseRel->button == sf::Mouse::Button::Left)
                {
                    m_frog.aimAt(m_mouseWorldPos);
                    if (auto proj = m_frog.releaseShot(m_chain.getActiveColors()))
                    {
                        m_projectiles.push_back(*proj);
                        m_audio.playSfx(Sfx::Shoot, 1.0f);
                    }
                }
            }

            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                if (key->code == sf::Keyboard::Key::F11 ||
                    (key->code == sf::Keyboard::Key::Enter && key->alt))
                {
                    toggleFullscreen();
                }
                else if (key->code == sf::Keyboard::Key::M)
                {
                    m_audio.toggleMuted();
                    m_audio.playSfx(Sfx::UiClick);
                }
                else if (key->code == sf::Keyboard::Key::Space && m_state == State::Playing)
                {
                    m_frog.swapColors();
                    m_audio.playSfx(Sfx::Swap);
                }
                else if (key->code == sf::Keyboard::Key::P || key->code == sf::Keyboard::Key::Escape)
                {
                    if (m_state == State::Playing)
                    {
                        m_frog.cancelDraw();
                        m_state = State::Paused;
                    }
                    else if (m_state == State::Paused)
                        m_state = State::Playing;
                    else if (m_state == State::StageSelect)
                        m_state = State::Title;
                }
                else if (key->code == sf::Keyboard::Key::R && m_state == State::Paused)
                {
                    loadLevel(m_levelIndex);
                    m_state = State::Playing;
                }
                else if (key->code == sf::Keyboard::Key::Enter)
                {
                    auto buttons = buildActiveMenuButtons();
                    if (!buttons.empty() && buttons.front().onClick)
                        buttons.front().onClick();
                }
            }
        }
    }

    void Game::updateProjectiles(float dt)
    {
        for (auto it = m_projectiles.begin(); it != m_projectiles.end();)
        {
            const sf::Vector2f stepVec = it->vel * dt;
            const float stepDist = vecLength(stepVec);
            const int subSteps = std::max(1, static_cast<int>(std::ceil(stepDist / 8.f)));
            const sf::Vector2f delta = stepVec / static_cast<float>(subSteps);

            bool consumed = false;
            const float subDist = vecLength(delta);
            for (int s = 0; s < subSteps; ++s)
            {
                it->pos += delta;
                it->rollDist += subDist;

                if (m_chain.tryInsertProjectile(it->pos, it->color))
                {
                    m_audio.playSfx(Sfx::Insert);
                    consumed = true;
                    break;
                }
            }

            const bool outOfBounds =
                it->pos.x < -MARBLE_DIAMETER || it->pos.x > PLAYFIELD_WIDTH + MARBLE_DIAMETER ||
                it->pos.y < -MARBLE_DIAMETER || it->pos.y > PLAYFIELD_HEIGHT + MARBLE_DIAMETER;

            if (!consumed && outOfBounds)
                m_shotLeftField = true;

            if (consumed || outOfBounds)
                it = m_projectiles.erase(it);
            else
                ++it;
        }
    }

    void Game::update(float dt)
    {
        m_effects.update(dt);
        m_audio.setMusicDucked(m_state != State::Playing);

        if (m_state != State::Playing)
            return;

        // Track the cursor every frame instead of only on mouse-move events, so the
        // shooter keeps up with the pointer even when Windows coalesces those events.
        const sf::Vector2f cursorWorld =
            m_window.mapPixelToCoords(sf::Mouse::getPosition(m_window), m_baseView);
        if (cursorWorld.x < HUD_PANEL_X)
            m_frog.aimAt(cursorWorld);

        m_frog.update(dt);
        updateProjectiles(dt);

        const ChainStepResult step = m_chain.update(dt, true);

        if (!step.pops.empty())
        {
            for (const auto& pop : step.pops)
                m_effects.spawnPopBurst(pop.position, pop.color);

            const float comboPitch = 1.f + 0.12f * static_cast<float>(std::max(0, step.comboTriggered - 1));
            m_audio.playSfx(Sfx::Pop, comboPitch);

            m_score += step.pointsScored;
            if (step.comboTriggered > 0)
            {
                m_bestCombo = std::max(m_bestCombo, step.comboTriggered);
                m_effects.spawnScorePopup(step.comboCenter, step.pointsScored, step.comboTriggered);
                if (step.comboTriggered >= 2)
                    m_effects.addScreenShake(4.f * static_cast<float>(step.comboTriggered));
            }
        }

        // Shot streak: a shot that clears fruit extends it; any shot that lands with no
        // match or flies off the field breaks it back to nothing.
        const bool shotMissed = (step.shotMissed || m_shotLeftField);
        m_shotLeftField = false;

        if (shotMissed)
        {
            if (m_shotStreak >= 2)
                m_effects.spawnBanner("STREAK LOST", sf::Color(188, 170, 148));
            m_shotStreak = 0;
        }

        if (step.shotHit)
        {
            ++m_shotStreak;
            m_bestShotStreak = std::max(m_bestShotStreak, m_shotStreak);
            if (m_shotStreak >= 2)
                m_effects.spawnBanner(streakBannerLabel(m_shotStreak) + "  x" + std::to_string(m_shotStreak),
                                      streakBannerColor(m_shotStreak));
        }

        m_frog.syncWithActiveColors(m_chain.getActiveColors());

        if (step.reachedEnd)
        {
            m_audio.playSfx(Sfx::LifeLost);
            m_effects.addScreenShake(10.f);
            m_shotStreak = 0;
            --m_lives;
            m_state = (m_lives > 0) ? State::LifeLost : State::GameOver;
            return;
        }

        if (step.allCleared)
        {
            const bool finalStage = (m_levelIndex + 1 >= getAllLevels().size());
            m_audio.playSfx(finalStage ? Sfx::Victory : Sfx::StageClear);
            m_score += 500 * static_cast<int>(m_levelIndex + 1);
            m_state = State::LevelClear;
        }
    }

    void Game::drawCenteredText(const std::string& str,
                                sf::Vector2f center,
                                unsigned int size,
                                sf::Color color,
                                bool bold)
    {
        if (!m_assets.fontLoaded)
            return;

        sf::Text text(m_assets.font, str, size);
        if (bold)
            text.setStyle(sf::Text::Bold);
        const auto bounds = text.getLocalBounds();
        text.setOrigin({ bounds.position.x + bounds.size.x * 0.5f,
                         bounds.position.y + bounds.size.y * 0.5f });
        text.setPosition(center);
        text.setFillColor(color);
        text.setOutlineThickness(2.f);
        text.setOutlineColor(sf::Color(18, 12, 8, 220));
        m_window.draw(text);
    }

    float Game::measureTextWidthIn(const sf::Font& font, const std::string& str,
                                   unsigned int size, bool bold) const
    {
        sf::Text text(font, str, size);
        if (bold)
            text.setStyle(sf::Text::Bold);
        return text.getLocalBounds().size.x;
    }

    float Game::measureTextWidth(const std::string& str, unsigned int size, bool bold) const
    {
        if (!m_assets.fontLoaded)
            return 0.f;

        return measureTextWidthIn(m_assets.font, str, size, bold);
    }

    void Game::drawTitleText(const std::string& str, sf::Vector2f center,
                             unsigned int size, sf::Color color)
    {
        if (!m_assets.fontLoaded && !m_assets.titleFontLoaded)
            return;

        const sf::Font& display = m_assets.displayFont();
        const float outline = std::max(3.f, static_cast<float>(size) * 0.13f);

        auto drawAt = [&](sf::Vector2f pos, sf::Color fill)
        {
            sf::Text text(display, str, size);
            const auto bounds = text.getLocalBounds();
            text.setOrigin({ bounds.position.x + bounds.size.x * 0.5f,
                             bounds.position.y + bounds.size.y * 0.5f });
            text.setPosition(pos);
            text.setFillColor(fill);
            text.setOutlineThickness(outline);
            text.setOutlineColor(sf::Color(26, 15, 8, 235));
            m_window.draw(text);
        };

        drawAt({ center.x + 2.f, center.y + 3.f }, sf::Color(14, 9, 5, 195));
        drawAt(center, color);
    }

    void Game::drawTextShadowed(const std::string& str, sf::Vector2f center,
                                unsigned int size, sf::Color color, bool bold)
    {
        drawCenteredText(str, { center.x + 2.f, center.y + 3.f }, size,
                         sf::Color(10, 7, 4, 205), bold);
        drawCenteredText(str, center, size, color, bold);
    }

    void Game::drawPanelCard(sf::FloatRect rect, sf::Color border)
    {
        sf::RectangleShape shadow({ rect.size.x + 6.f, rect.size.y + 8.f });
        shadow.setPosition({ rect.position.x + 6.f, rect.position.y + 9.f });
        shadow.setFillColor(sf::Color(8, 5, 3, 155));
        m_window.draw(shadow);

        drawQuadGradient(m_window, rect,
                         sf::Color(82, 62, 40), sf::Color(80, 60, 39),
                         sf::Color(47, 34, 22), sf::Color(49, 36, 23));

        sf::RectangleShape outline(rect.size);
        outline.setPosition(rect.position);
        outline.setFillColor(sf::Color::Transparent);
        outline.setOutlineThickness(2.5f);
        outline.setOutlineColor(border);
        m_window.draw(outline);

        sf::RectangleShape inner({ rect.size.x - 12.f, rect.size.y - 12.f });
        inner.setPosition({ rect.position.x + 6.f, rect.position.y + 6.f });
        inner.setFillColor(sf::Color::Transparent);
        inner.setOutlineThickness(1.f);
        inner.setOutlineColor(sf::Color(255, 238, 200, 42));
        m_window.draw(inner);

        sf::RectangleShape sheen({ rect.size.x - 8.f, 2.f });
        sheen.setPosition({ rect.position.x + 4.f, rect.position.y + 4.f });
        sheen.setFillColor(sf::Color(255, 242, 208, 70));
        m_window.draw(sheen);
    }

    void Game::drawCornerOrnaments(sf::FloatRect rect, sf::Color color, float size)
    {
        const sf::Vector2f corners[4] = {
            { rect.position.x + size * 2.2f, rect.position.y + size * 2.2f },
            { rect.position.x + rect.size.x - size * 2.2f, rect.position.y + size * 2.2f },
            { rect.position.x + size * 2.2f, rect.position.y + rect.size.y - size * 2.2f },
            { rect.position.x + rect.size.x - size * 2.2f, rect.position.y + rect.size.y - size * 2.2f }
        };

        for (const auto& p : corners)
        {
            sf::CircleShape diamond(size, 4);
            diamond.setOrigin({ size, size });
            diamond.setPosition(p);
            diamond.setFillColor(color);
            m_window.draw(diamond);
        }
    }

    void Game::drawSectionTitle(const std::string& label, sf::Vector2f center, sf::Color color)
    {
        drawCenteredText(label, center, 12u, color, true);

        const float halfText = measureTextWidth(label, 12u, true) * 0.5f;
        const float gap = 9.f;
        const float ruleLen = 30.f;

        sf::RectangleShape rule({ ruleLen, 1.5f });
        rule.setFillColor(sf::Color(color.r, color.g, color.b, 115));
        rule.setPosition({ center.x - halfText - gap - ruleLen, center.y - 0.75f });
        m_window.draw(rule);
        rule.setPosition({ center.x + halfText + gap, center.y - 0.75f });
        m_window.draw(rule);

        for (int side = -1; side <= 1; side += 2)
        {
            sf::CircleShape tip(2.f, 4);
            tip.setOrigin({ 2.f, 2.f });
            tip.setPosition({ center.x + static_cast<float>(side) * (halfText + gap + ruleLen + 5.f),
                              center.y });
            tip.setFillColor(sf::Color(color.r, color.g, color.b, 145));
            m_window.draw(tip);
        }
    }

    void Game::drawKeyRow(const std::string& key, const std::string& action, float y)
    {
        const float keyW = std::max(64.f, measureTextWidth(key, 10u, true) + 18.f);
        const sf::FloatRect chipRect({ HUD_PANEL_X + 40.f, y - 10.f }, { keyW, 20.f });

        sf::RectangleShape chip(chipRect.size);
        chip.setPosition(chipRect.position);
        chip.setFillColor(sf::Color(32, 23, 15));
        chip.setOutlineThickness(1.f);
        chip.setOutlineColor(sf::Color(202, 164, 106, 160));
        m_window.draw(chip);

        sf::RectangleShape chipSheen({ keyW - 4.f, 1.f });
        chipSheen.setPosition({ chipRect.position.x + 2.f, chipRect.position.y + 2.f });
        chipSheen.setFillColor(sf::Color(255, 240, 205, 45));
        m_window.draw(chipSheen);

        drawCenteredText(key, { chipRect.position.x + keyW * 0.5f, y }, 10u, HUD_GOLD_ACCENT);

        const float regionStart = chipRect.position.x + keyW + 12.f;
        const float regionEnd = HUD_PANEL_X + HUD_PANEL_WIDTH - 32.f;
        drawCenteredText(action, { (regionStart + regionEnd) * 0.5f, y }, 10u,
                         sf::Color(236, 224, 198, 225), false);
    }

    void Game::drawVignette()
    {
        const float w = static_cast<float>(WINDOW_WIDTH);
        const float h = static_cast<float>(WINDOW_HEIGHT);

        drawQuadGradient(m_window, { { 0.f, 0.f }, { w, 120.f } },
                         sf::Color(8, 6, 4, 165), sf::Color(8, 6, 4, 165),
                         sf::Color(8, 6, 4, 0), sf::Color(8, 6, 4, 0));
        drawQuadGradient(m_window, { { 0.f, h - 180.f }, { w, 180.f } },
                         sf::Color(8, 6, 4, 0), sf::Color(8, 6, 4, 0),
                         sf::Color(8, 6, 4, 195), sf::Color(8, 6, 4, 195));
        drawQuadGradient(m_window, { { 0.f, 0.f }, { 140.f, h } },
                         sf::Color(8, 6, 4, 145), sf::Color(8, 6, 4, 0),
                         sf::Color(8, 6, 4, 0), sf::Color(8, 6, 4, 145));
        drawQuadGradient(m_window, { { w - 140.f, 0.f }, { 140.f, h } },
                         sf::Color(8, 6, 4, 0), sf::Color(8, 6, 4, 145),
                         sf::Color(8, 6, 4, 145), sf::Color(8, 6, 4, 0));
    }

    void Game::drawButtons(const std::vector<UiButton>& buttons, bool showFlankingMarbles)
    {
        for (std::size_t i = 0; i < buttons.size(); ++i)
        {
            const auto& btn = buttons[i];
            const bool hovered = btn.bounds.contains(m_mouseWorldPos);
            const float lift = hovered ? 2.f : 0.f;
            const sf::FloatRect vis({ btn.bounds.position.x, btn.bounds.position.y - lift },
                                    btn.bounds.size);

            // Soft drop shadow (deeper while hovered)
            sf::RectangleShape shadow({ vis.size.x + 4.f, vis.size.y + 6.f });
            shadow.setPosition({ vis.position.x + 5.f, vis.position.y + 7.f });
            shadow.setFillColor(sf::Color(8, 5, 3, hovered ? 190 : 145));
            m_window.draw(shadow);

            // Warm glow ring behind the hovered button
            if (hovered)
            {
                sf::RectangleShape glow({ vis.size.x + 10.f, vis.size.y + 10.f });
                glow.setPosition({ vis.position.x - 5.f, vis.position.y - 5.f });
                glow.setFillColor(sf::Color::Transparent);
                glow.setOutlineThickness(3.f);
                glow.setOutlineColor(sf::Color(255, 216, 120, 55));
                m_window.draw(glow);
            }

            const sf::Color top = btn.primary
                ? (hovered ? sf::Color(164, 124, 60) : sf::Color(132, 98, 46))
                : (hovered ? sf::Color(104, 81, 56) : sf::Color(82, 63, 44));
            const sf::Color bottom = btn.primary
                ? (hovered ? sf::Color(110, 79, 38) : sf::Color(88, 63, 32))
                : (hovered ? sf::Color(66, 50, 34) : sf::Color(54, 41, 29));
            drawQuadGradient(m_window, vis, top, top, bottom, bottom);

            sf::RectangleShape rect(vis.size);
            rect.setPosition(vis.position);
            rect.setFillColor(sf::Color::Transparent);
            rect.setOutlineThickness(hovered ? 2.5f : 2.f);
            rect.setOutlineColor((hovered || btn.primary) ? HUD_GOLD_ACCENT : sf::Color(196, 164, 114));
            m_window.draw(rect);

            sf::RectangleShape inner({ vis.size.x - 8.f, vis.size.y - 8.f });
            inner.setPosition({ vis.position.x + 4.f, vis.position.y + 4.f });
            inner.setFillColor(sf::Color::Transparent);
            inner.setOutlineThickness(1.f);
            inner.setOutlineColor(sf::Color(255, 240, 205, hovered ? 60 : 34));
            m_window.draw(inner);

            sf::RectangleShape sheen({ vis.size.x - 10.f, 2.f });
            sheen.setPosition({ vis.position.x + 5.f, vis.position.y + 3.f });
            sheen.setFillColor(sf::Color(255, 244, 215, hovered ? 100 : 60));
            m_window.draw(sheen);

            const sf::Vector2f center{
                vis.position.x + vis.size.x * 0.5f,
                vis.position.y + vis.size.y * 0.5f
            };
            const unsigned int fontSize =
                btn.bounds.size.y >= 50.f ? 20u :
                (btn.bounds.size.x < 160.f ? 12u : 16u);

            drawCenteredText(btn.label, { center.x + 1.f, center.y + 2.f }, fontSize,
                             sf::Color(12, 8, 5, 215));
            drawCenteredText(btn.label, center, fontSize,
                             hovered ? HUD_GOLD_ACCENT : HUD_TEXT_CREAM);

            if (showFlankingMarbles && hovered)
            {
                const auto color = static_cast<MarbleColor>(i % static_cast<std::size_t>(MarbleColor::Count));
                const float pad = 26.f;
                drawMarbleSprite(m_window, m_assets, { vis.position.x - pad, center.y }, color, 0.72f, m_elapsedSec * 90.f, true);
                drawMarbleSprite(m_window, m_assets, { vis.position.x + vis.size.x + pad, center.y }, color, 0.72f, -m_elapsedSec * 90.f, true);
            }
        }
    }

    void Game::drawMenuBackground()
    {
        if (m_assets.grassTileTexture.getSize().x > 0)
        {
            sf::Sprite tiledBg(m_assets.grassTileTexture,
                               sf::IntRect({ 0, 0 }, { static_cast<int>(WINDOW_WIDTH), static_cast<int>(WINDOW_HEIGHT) }));
            m_window.draw(tiledBg);
        }

        sf::Sprite theme(m_assets.themeBackgroundTexture);
        theme.setPosition({ 160.f, 0.f });
        m_window.draw(theme);

        sf::RectangleShape veil({ static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT) });
        veil.setFillColor(sf::Color(16, 20, 10, 155));
        m_window.draw(veil);

        drawVignette();
    }

    void Game::drawMainMenu()
    {
        drawMenuBackground();

        const float cx = static_cast<float>(WINDOW_WIDTH) * 0.5f;
        const sf::FloatRect cardRect({ cx - 350.f, 70.f }, { 700.f, 560.f });
        drawPanelCard(cardRect, HUD_GOLD_ACCENT);
        drawCornerOrnaments(cardRect, HUD_GOLD_ACCENT, 4.5f);

        // Animated 6-frame slingshot shooter
        const int animFrame = static_cast<int>(m_elapsedSec * 5.f) % 6;
        sf::Sprite shooter(m_assets.shooterSheetTexture, sf::IntRect({ animFrame * 32, 0 }, { 32, 48 }));
        shooter.setOrigin({ 16.f, 38.5f });
        shooter.setPosition({ cx, 146.f });
        shooter.setScale({ 1.9f, 1.9f });
        shooter.setRotation(sf::degrees(std::sin(m_elapsedSec * 1.4f) * 18.f));
        m_window.draw(shooter);

        // Fruit wordmark: rounded display face, juicy per-letter colours, dark candy outline
        const sf::Font& titleFace = m_assets.displayFont();
        unsigned int titleSize = 64u;
        float wZuka = measureTextWidthIn(titleFace, "ZUKA", titleSize, false);
        float wFruity = measureTextWidthIn(titleFace, "FRUITY", titleSize, false);
        const float titleGap = 18.f;
        while (wZuka + titleGap + wFruity > 600.f && titleSize > 36u)
        {
            titleSize -= 2u;
            wZuka = measureTextWidthIn(titleFace, "ZUKA", titleSize, false);
            wFruity = measureTextWidthIn(titleFace, "FRUITY", titleSize, false);
        }

        const float totalTitle = wZuka + titleGap + wFruity;
        const float titleLeft = cx - totalTitle * 0.5f;
        const float titleY = 206.f;
        const float titleOutline = std::max(4.f, static_cast<float>(titleSize) * 0.11f);

        sf::Text fullProbe(titleFace, "ZUKA FRUITY", titleSize);
        const auto fullBounds = fullProbe.getLocalBounds();
        const float wordTop = titleY - fullBounds.position.y - fullBounds.size.y * 0.5f;

        auto drawWordmark = [&](const std::string& word, float leftX,
                                const std::vector<sf::Color>& colors, bool shadow)
        {
            float penX = leftX + (shadow ? 2.f : 0.f);
            const float penY = wordTop + (shadow ? 3.f : 0.f);

            for (std::size_t i = 0; i < word.size(); ++i)
            {
                const char32_t codepoint = static_cast<char32_t>(static_cast<unsigned char>(word[i]));
                const auto& glyph = titleFace.getGlyph(codepoint, titleSize, false, titleOutline);

                sf::Text letter(titleFace, std::string(1, word[i]), titleSize);
                letter.setPosition({ penX, penY });
                letter.setOutlineThickness(titleOutline);

                if (shadow)
                {
                    letter.setFillColor(sf::Color(14, 9, 5, 200));
                    letter.setOutlineColor(sf::Color(14, 9, 5, 200));
                }
                else
                {
                    letter.setFillColor(colors[i % colors.size()]);
                    letter.setOutlineColor(sf::Color(26, 15, 8, 235));
                }

                m_window.draw(letter);
                penX += glyph.advance;
            }
        };

        const std::vector<sf::Color> zukaColors(1, sf::Color(246, 176, 52));
        const std::vector<sf::Color> fruityColors = {
            getParticleColor(MarbleColor::Red),
            getParticleColor(MarbleColor::Orange),
            getParticleColor(MarbleColor::Yellow),
            getParticleColor(MarbleColor::Green),
            getParticleColor(MarbleColor::Blue),
            getParticleColor(MarbleColor::Purple)
        };

        drawWordmark("ZUKA", titleLeft, zukaColors, true);
        drawWordmark("FRUITY", titleLeft + wZuka + titleGap, fruityColors, true);
        drawWordmark("ZUKA", titleLeft, zukaColors, false);
        drawWordmark("FRUITY", titleLeft + wZuka + titleGap, fruityColors, false);

        // Bobbing fruit accents flanking the wordmark
        const float accentBob = std::sin(m_elapsedSec * 2.6f) * 3.f;
        drawMarbleSprite(m_window, m_assets, { titleLeft - 38.f, titleY + accentBob },
                         MarbleColor::Red, 0.72f, std::sin(m_elapsedSec * 1.9f) * 12.f, true);
        drawMarbleSprite(m_window, m_assets, { titleLeft + totalTitle + 38.f, titleY + accentBob },
                         MarbleColor::Green, 0.72f, -std::sin(m_elapsedSec * 1.9f) * 12.f, true);

        // Subtitle framed by fine gold rules
        const std::string subtitle = "MEADOW ORCHARD EDITION";
        const float subtitleHalf = measureTextWidth(subtitle, 14u, false) * 0.5f;
        drawCenteredText(subtitle, { cx, 260.f }, 14u, sf::Color(238, 224, 192, 215), false);

        sf::RectangleShape subRule({ 46.f, 1.5f });
        subRule.setFillColor(sf::Color(238, 192, 68, 130));
        subRule.setPosition({ cx - subtitleHalf - 60.f, 259.25f });
        m_window.draw(subRule);
        subRule.setPosition({ cx + subtitleHalf + 14.f, 259.25f });
        m_window.draw(subRule);

        sf::CircleShape subDiamond(3.f, 4);
        subDiamond.setOrigin({ 3.f, 3.f });
        subDiamond.setPosition({ cx, 274.f });
        subDiamond.setFillColor(sf::Color(238, 192, 68, 190));
        m_window.draw(subDiamond);

        // Bobbing fruit roster
        constexpr int kFruitCount = static_cast<int>(MarbleColor::Count);
        for (int i = 0; i < kFruitCount; ++i)
        {
            const float offset = (static_cast<float>(i) - 2.5f) * 54.f;
            const float bob = std::sin(m_elapsedSec * 3.2f + static_cast<float>(i) * 0.8f) * 4.f;
            const float tilt = std::sin(m_elapsedSec * 2.4f + static_cast<float>(i)) * 12.f;
            drawMarbleSprite(m_window,
                             m_assets,
                             { cx + offset, 296.f + bob },
                             static_cast<MarbleColor>(i),
                             0.92f,
                             tilt,
                             true);
        }

        drawButtons(buildActiveMenuButtons(), true);

        // Footer hint strip
        sf::RectangleShape footRule({ 300.f, 1.5f });
        footRule.setFillColor(sf::Color(238, 192, 68, 80));
        footRule.setPosition({ cx - 150.f, 599.f });
        m_window.draw(footRule);

        drawCenteredText("F11 : Fullscreen    |    M : Mute    |    Space : Swap",
                         { cx, 618.f }, 12u, sf::Color(196, 168, 126), false);
    }

    void Game::drawStageSelectMenu()
    {
        drawMenuBackground();

        const float cx = static_cast<float>(WINDOW_WIDTH) * 0.5f;
        const sf::FloatRect cardRect({ cx - 330.f, 70.f }, { 660.f, 560.f });
        drawPanelCard(cardRect, HUD_GOLD_ACCENT);
        drawCornerOrnaments(cardRect, HUD_GOLD_ACCENT, 4.5f);

        drawTextShadowed("SELECT STAGE", { cx, 134.f }, 36u, HUD_GOLD_ACCENT);
        drawCenteredText("Choose any temple gauntlet to begin", { cx, 172.f }, 14u,
                         sf::Color(238, 224, 192, 215), false);

        sf::RectangleShape headingRule({ 260.f, 1.5f });
        headingRule.setFillColor(sf::Color(238, 192, 68, 95));
        headingRule.setPosition({ cx - 130.f, 192.f });
        m_window.draw(headingRule);

        sf::CircleShape headingDiamond(3.5f, 4);
        headingDiamond.setOrigin({ 3.5f, 3.5f });
        headingDiamond.setPosition({ cx, 192.75f });
        headingDiamond.setFillColor(sf::Color(238, 192, 68, 210));
        m_window.draw(headingDiamond);

        drawButtons(buildActiveMenuButtons(), true);
    }

    void Game::drawHudPanel()
    {
        // Deep wood gradient, with a soft shadow spilling onto the playfield
        drawQuadGradient(m_window,
                         { { HUD_PANEL_X, 0.f }, { HUD_PANEL_WIDTH, PLAYFIELD_HEIGHT } },
                         sf::Color(52, 39, 26), sf::Color(52, 39, 26),
                         sf::Color(27, 19, 12), sf::Color(27, 19, 12));

        drawQuadGradient(m_window,
                         { { HUD_PANEL_X - 16.f, 0.f }, { 16.f, PLAYFIELD_HEIGHT } },
                         sf::Color(10, 7, 4, 130), sf::Color(10, 7, 4, 0),
                         sf::Color(10, 7, 4, 0), sf::Color(10, 7, 4, 130));

        sf::RectangleShape divider({ 8.f, PLAYFIELD_HEIGHT });
        divider.setPosition({ HUD_PANEL_X, 0.f });
        divider.setFillColor(TRACK_OUTER_SHADOW);
        m_window.draw(divider);

        sf::RectangleShape dividerTrim({ 3.f, PLAYFIELD_HEIGHT });
        dividerTrim.setPosition({ HUD_PANEL_X + 2.f, 0.f });
        dividerTrim.setFillColor(TRACK_RIM_HIGHLIGHT);
        m_window.draw(dividerTrim);

        auto cardRect = [](float y, float height)
        {
            return sf::FloatRect({ HUD_PANEL_X + 22.f, y }, { HUD_PANEL_WIDTH - 36.f, height });
        };

        const float cx = HUD_PANEL_X + 164.f;
        const auto& levels = getAllLevels();
        const LevelConfig& cfg = levels[m_levelIndex];

        // Title Banner
        drawPanelCard(cardRect(18.f, 70.f), HUD_GOLD_ACCENT);
        drawTitleText("ZUKA FRUITY", { cx, 42.f }, 22u, sf::Color(246, 176, 52));
        drawCenteredText("STAGE " + std::to_string(m_levelIndex + 1) + " / " + std::to_string(levels.size()) +
                             "  -  " + cfg.name,
                         { cx, 67.f }, 12u, sf::Color(238, 224, 192, 220), false);

        // Score, best chain and shot streak
        drawPanelCard(cardRect(102.f, 108.f), TRACK_RIM_HIGHLIGHT);
        drawSectionTitle("SCORE", { cx, 118.f }, sf::Color(214, 178, 120));
        drawTextShadowed(std::to_string(m_score), { cx, 150.f }, 32u, HUD_TEXT_CREAM);
        drawCenteredText("BEST CHAIN  x" + std::to_string(m_bestCombo), { cx, 178.f }, 11u,
                         HUD_GOLD_ACCENT, false);
        drawCenteredText("STREAK x" + std::to_string(m_shotStreak) +
                             "    BEST x" + std::to_string(m_bestShotStreak),
                         { cx, 196.f }, 11u,
                         m_shotStreak >= 2 ? streakBannerColor(m_shotStreak) : sf::Color(232, 220, 196, 205),
                         false);

        // Fruit-basket progress: empty when the run starts, full when the orchard is saved.
        const float progress = runProgress();
        const int progressPercent = std::clamp(static_cast<int>(progress * 100.f), 0, 100);
        const int basketFrame = std::min(9, progressPercent / 10);
        const bool orchardFull = progressPercent >= 100;

        drawPanelCard(cardRect(224.f, 84.f), orchardFull ? HUD_GOLD_ACCENT : TRACK_RIM_HIGHLIGHT);
        drawSectionTitle(orchardFull ? "ORCHARD FULL" : "GAME PROGRESS",
                         { cx + 38.f, 241.f }, orchardFull ? HUD_GOLD_ACCENT : sf::Color(214, 178, 120));

        sf::Sprite basket(m_assets.basketProgressTexture,
                          sf::IntRect({ (orchardFull ? 10 : basketFrame) * 48, 0 }, { 48, 48 }));
        basket.setOrigin({ 24.f, 24.f });
        basket.setPosition({ HUD_PANEL_X + 66.f, 267.f });
        basket.setScale({ 1.5f, 1.5f });
        m_window.draw(basket);

        drawTextShadowed(std::to_string(progressPercent) + "%",
                         { cx + 38.f, 276.f }, 32u,
                         orchardFull ? HUD_GOLD_ACCENT : HUD_TEXT_CREAM);

        // Lives & Next Marble
        drawPanelCard(cardRect(322.f, 134.f), TRACK_RIM_HIGHLIGHT);
        drawCenteredText("LIVES", { cx - 64.f, 340.f }, 12u, sf::Color(214, 178, 120), false);
        for (int i = 0; i < MAX_LIVES; ++i)
        {
            const float lx = cx - 94.f + static_cast<float>(i) * 30.f;

            sf::CircleShape halo(13.f);
            halo.setOrigin({ 13.f, 13.f });
            halo.setPosition({ lx, 376.f });
            halo.setFillColor(sf::Color(0, 0, 0, 70));
            m_window.draw(halo);

            sf::CircleShape lifeOrb(10.f);
            lifeOrb.setOrigin({ 10.f, 10.f });
            lifeOrb.setPosition({ lx, 374.f });
            lifeOrb.setFillColor(i < m_lives ? HUD_GOLD_ACCENT : sf::Color(38, 29, 21));
            lifeOrb.setOutlineThickness(2.f);
            lifeOrb.setOutlineColor(i < m_lives ? sf::Color(255, 236, 176) : sf::Color(72, 55, 38));
            m_window.draw(lifeOrb);

            if (i < m_lives)
            {
                sf::CircleShape shine(2.5f);
                shine.setOrigin({ 2.5f, 2.5f });
                shine.setPosition({ lx - 3.f, 370.f });
                shine.setFillColor(sf::Color(255, 252, 236, 190));
                m_window.draw(shine);
            }
        }

        drawCenteredText("NEXT", { cx + 70.f, 340.f }, 12u, sf::Color(214, 178, 120), false);
        drawMarbleSprite(m_window, m_assets, { cx + 70.f, 380.f }, m_frog.nextColor(), 1.1f, 0.f, true);

        sf::RectangleShape cardRule({ HUD_PANEL_WIDTH - 84.f, 1.5f });
        cardRule.setPosition({ HUD_PANEL_X + 42.f, 401.f });
        cardRule.setFillColor(sf::Color(255, 238, 200, 36));
        m_window.draw(cardRule);

        drawCenteredText("READY", { cx, 424.f }, 11u, sf::Color(190, 162, 118), false);
        drawMarbleSprite(m_window, m_assets, { cx, 442.f }, m_frog.currentColor(), 0.65f, 0.f, false);

        // Controls Card with key chips
        drawPanelCard(cardRect(470.f, 132.f), TRACK_RIM_HIGHLIGHT);
        drawSectionTitle("CONTROLS", { cx, 490.f }, sf::Color(214, 178, 120));
        drawKeyRow("L-CLICK", "DRAW & SHOOT", 517.f);
        drawKeyRow("SPACE / R-CLICK", "SWAP ORB", 545.f);
        drawKeyRow("F11 / P", "FULLSCREEN / PAUSE", 573.f);

        // Interactive HUD quick-action buttons
        drawButtons(buildHudButtons(), false);
    }

    void Game::drawOverlayWithButtons(const std::string& heading,
                                      const std::string& subtext,
                                      sf::Color accent,
                                      const std::vector<UiButton>& buttons)
    {
        drawQuadGradient(m_window,
                         { { 0.f, 0.f }, { PLAYFIELD_WIDTH, PLAYFIELD_HEIGHT } },
                         sf::Color(9, 6, 4, 195), sf::Color(9, 6, 4, 195),
                         sf::Color(5, 3, 2, 220), sf::Color(5, 3, 2, 220));

        const float topY = buttons.size() >= 5 ? 168.f : 200.f;
        const float boxHeight = (buttons.size() >= 5 ? 148.f : 180.f) + static_cast<float>(buttons.size()) * 54.f;
        const float cx = PLAYFIELD_WIDTH * 0.5f;
        const sf::FloatRect boxRect({ cx - 250.f, topY }, { 500.f, boxHeight });

        drawPanelCard(boxRect, accent);
        drawCornerOrnaments(boxRect, accent, 4.f);

        sf::RectangleShape band({ boxRect.size.x - 16.f, 3.f });
        band.setPosition({ boxRect.position.x + 8.f, boxRect.position.y + 7.f });
        band.setFillColor(sf::Color(accent.r, accent.g, accent.b, 165));
        m_window.draw(band);

        drawTextShadowed(heading, { cx, topY + 44.f }, 34u, accent);

        sf::RectangleShape headRule({ 180.f, 2.f });
        headRule.setFillColor(sf::Color(accent.r, accent.g, accent.b, 120));
        headRule.setPosition({ cx - 90.f, topY + 70.f });
        m_window.draw(headRule);

        sf::CircleShape headDiamond(3.5f, 4);
        headDiamond.setOrigin({ 3.5f, 3.5f });
        headDiamond.setPosition({ cx, topY + 71.f });
        headDiamond.setFillColor(accent);
        m_window.draw(headDiamond);

        drawCenteredText(subtext, { cx, topY + 92.f }, 16u, sf::Color(240, 228, 202), false);

        drawButtons(buttons, true);
    }

    void Game::render()
    {
        m_window.clear(sf::Color(18, 13, 9));
        m_window.setView(m_baseView);

        if (m_state == State::Title)
        {
            drawMainMenu();
            m_window.display();
            return;
        }

        if (m_state == State::StageSelect)
        {
            drawStageSelectMenu();
            m_window.display();
            return;
        }

        // Apply subtle camera shake to the playfield while keeping HUD steady
        const sf::Vector2f shake = m_effects.shakeOffset();
        sf::View playView = m_baseView;
        playView.move(-shake);
        m_window.setView(playView);

        const auto& levels = getAllLevels();
        const sf::Vector2f frogPos = levels[m_levelIndex].frogPos;

        m_path.drawBackgroundAndTrack(m_window, m_assets, frogPos, m_chain.dangerRatio(), m_elapsedSec);
        m_chain.draw(m_window, m_assets);

        for (const auto& proj : m_projectiles)
            drawRollingFruitSprite(m_window, m_assets, proj.pos, proj.color, proj.rollDist, proj.vel, 1.f, true);

        m_frog.draw(m_window, m_assets);
        m_effects.draw(m_window, m_assets);

        // Restore unshaken view for HUD and overlays
        m_window.setView(m_baseView);
        drawHudPanel();

        const auto buttons = buildActiveMenuButtons();
        switch (m_state)
        {
        case State::Paused:
            drawOverlayWithButtons("PAUSED",
                                   "Stage " + std::to_string(m_levelIndex + 1) + " - " + levels[m_levelIndex].name,
                                   HUD_GOLD_ACCENT,
                                   buttons);
            break;
        case State::LifeLost:
            drawOverlayWithButtons("CHAIN BREACHED!",
                                   "Lives Remaining: " + std::to_string(m_lives),
                                   sf::Color(235, 75, 65),
                                   buttons);
            break;
        case State::LevelClear:
            drawOverlayWithButtons("STAGE CLEARED!",
                                   "Total Score: " + std::to_string(m_score),
                                   sf::Color(86, 212, 112),
                                   buttons);
            break;
        case State::GameOver:
            drawOverlayWithButtons("GAME OVER",
                                   "Final Score: " + std::to_string(m_score),
                                   sf::Color(235, 75, 65),
                                   buttons);
            break;
        case State::Victory:
            drawOverlayWithButtons("ORCHARD SAVED!",
                                   "All 5 Stages Cleared! Score: " + std::to_string(m_score),
                                   HUD_GOLD_ACCENT,
                                   buttons);
            break;
        default:
            break;
        }

        m_window.display();
    }
}
