#include <SFML/Graphics.hpp>
#include <nlohmann/json.hpp>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--self-test") {
        const auto config = nlohmann::json::parse(R"({"tile_size":32})");
        if (config.at("tile_size").get<int>() != 32) return 1;
        sf::Clock clock;
        std::cout << "JSON parsing and SFML system initialization passed\n";
        return clock.getElapsedTime().asMicroseconds() < 0 ? 1 : 0;
    }
    sf::RenderWindow window(sf::VideoMode(800, 600), "Roguelike engine - starter");
    window.setFramerateLimit(60);
    sf::RectangleShape player({28.f, 28.f});
    player.setPosition(384.f, 288.f);
    player.setFillColor(sf::Color::Green);
    unsigned frames = 0;
    while (window.isOpen()) {
        sf::Event event{};
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) window.close();
            if (event.type == sf::Event::KeyPressed && event.key.code == sf::Keyboard::Escape)
                window.close();
        }
        if (!window.isOpen()) break;
        window.clear(sf::Color(24, 24, 32));
        window.draw(player);
        window.display();
        if (mode == "--smoke-window" && ++frames >= 3) window.close();
    }
    std::cout << "Window closed normally\n";
}
