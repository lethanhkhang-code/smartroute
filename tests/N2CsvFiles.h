#pragma once
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>

// Tao thu muc rieng cho moi lan chay. Chi xoa dung tep ma test da tao.
class N2CsvFiles {
    std::string directory_;
public:
    N2CsvFiles() {
        std::random_device random;
        for (int attempt = 0; attempt < 10; ++attempt) {
            directory_ = "n2_csv_" + std::to_string(random());
            if (std::filesystem::create_directory(directory_)) return;
        }
        throw std::runtime_error("cannot create test directory");
    }
    N2CsvFiles(const N2CsvFiles&) = delete;
    N2CsvFiles& operator=(const N2CsvFiles&) = delete;

    std::string path(const std::string& name) const {
        return directory_ + "/" + name;
    }

    ~N2CsvFiles() {
        std::error_code error;
        for (const char* file : {"sr_test_nodes.csv", "sr_test_edges.csv", "n2_test_prices.csv"}) {
            std::filesystem::remove(path(file), error);
        }
        std::filesystem::remove(directory_, error);
    }
};
