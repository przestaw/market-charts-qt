#include "settings.hpp"

#include <fkYAML/node.hpp>
#include <stdexcept>

Settings parseSettings(const QByteArray& yaml) {
  const auto config   = fkyaml::node::deserialize(yaml.toStdString());
  const auto required = [&](const char* key) {
    if (!config.contains(key) || !config.at(key).is_string()) {
      throw std::runtime_error(std::string("Brak lub nieprawidłowa wartość: ") + key);
    }
    const auto value = QString::fromStdString(config.at(key).as_str());
    if (value.trimmed().isEmpty())
      throw std::runtime_error(std::string("Pusta wartość: ") + key);
    return value;
  };
  return {required("source"), required("instrument"), required("range"), required("currency"),
          required("unit")};
}
