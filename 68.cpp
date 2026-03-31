#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <iomanip>
#include <numeric>
#include <cmath>
#include <limits>

class CSVAnalyzer {
public:
    struct ColumnStats {
        double min = std::numeric_limits<double>::max();
        double max = std::numeric_limits<double>::min();
        double sum = 0.0;
        double mean = 0.0;
        double median = 0.0;
        double stddev = 0.0;
        size_t count = 0;
        size_t missing = 0;
    };

    void analyze(const std::string& filename, char delimiter = ',') {
        std::ifstream file(filename);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open file: " + filename);
        }

        std::string line;
        std::vector<std::string> headers;
        std::vector<std::vector<double>> columns;
        size_t line_number = 0;

        // Read headers
        if (std::getline(file, line)) {
            headers = split_line(line, delimiter);
            columns.resize(headers.size());
        }

        // Read data rows
        while (std::getline(file, line)) {
            line_number++;
            std::vector<std::string> cells = split_line(line, delimiter);
            
            if (cells.size() != headers.size()) {
                std::cerr << "Warning: Line " << line_number 
                        << " has " << cells.size() 
                        << " columns (expected " << headers.size() 
                        << ") - skipping\n";
                continue;
            }

            for (size_t i = 0; i < cells.size(); i++) {
                try {
                    double value = parse_cell(cells[i]);
                    columns[i].push_back(value);
                } catch (const std::invalid_argument&) {
                    // Track missing values
                }
            }
        }

        // Calculate statistics
        stats_.resize(headers.size());
        for (size_t i = 0; i < headers.size(); i++) {
            calculate_stats(columns[i], stats_[i]);
            stats_[i].missing = line_number - stats_[i].count;
        }

        // Store headers
        headers_ = headers;
    }

    void print_report() const {
        std::cout << "\nCSV Analysis Report\n";
        std::cout << "===================\n";
        
        for (size_t i = 0; i < headers_.size(); i++) {
            std::cout << "\nColumn " << (i + 1) << " (" << headers_[i] << ")\n";
            std::cout << std::string(30, '-') << "\n";
            
            const ColumnStats& s = stats_[i];
            std::cout << std::fixed << std::setprecision(3);
            std::cout << "Valid values:    " << s.count << "\n";
            std::cout << "Missing values: " << s.missing << "\n";
            std::cout << "Minimum:        " << s.min << "\n";
            std::cout << "Maximum:        " << s.max << "\n";
            std::cout << "Mean:           " << s.mean << "\n";
            std::cout << "Median:         " << s.median << "\n";
            std::cout << "Std Deviation:  " << s.stddev << "\n";
            std::cout << "Sum:            " << s.sum << "\n";
        }
    }

private:
    std::vector<std::string> headers_;
    std::vector<ColumnStats> stats_;

    std::vector<std::string> split_line(const std::string& line, char delimiter) {
        std::vector<std::string> cells;
        std::stringstream ss(line);
        std::string cell;
        
        while (std::getline(ss, cell, delimiter)) {
            cell = trim(cell);
            cells.push_back(cell);
        }
        
        return cells;
    }

    std::string trim(const std::string& s) {
        size_t start = s.find_first_not_of(" \t\"");
        size_t end = s.find_last_not_of(" \t\"");
        if (start == std::string::npos) return "";
        return s.substr(start, end - start + 1);
    }

    double parse_cell(const std::string& cell) {
        if (cell.empty()) throw std::invalid_argument("Missing value");
        
        try {
            return std::stod(cell);
        } catch (const std::exception&) {
            throw std::invalid_argument("Invalid numeric value: " + cell);
        }
    }

    void calculate_stats(const std::vector<double>& data, ColumnStats& stats) {
        if (data.empty()) return;

        stats.count = data.size();
        stats.sum = std::accumulate(data.begin(), data.end(), 0.0);
        stats.mean = stats.sum / stats.count;
        
        // Min/max
        auto [min_it, max_it] = std::minmax_element(data.begin(), data.end());
        stats.min = *min_it;
        stats.max = *max_it;

        // Median
        std::vector<double> sorted(data);
        std::sort(sorted.begin(), sorted.end());
        stats.median = (sorted.size() % 2 == 0) 
            ? (sorted[sorted.size()/2 - 1] + sorted[sorted.size()/2]) / 2.0
            : sorted[sorted.size()/2];

        // Standard deviation
        double sq_sum = 0.0;
        for (double val : data) {
            sq_sum += (val - stats.mean) * (val - stats.mean);
        }
        stats.stddev = std::sqrt(sq_sum / stats.count);
    }
};

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cout << "Usage: " << argv[0] << " <input.csv>\n";
        return 1;
    }

    try {
        CSVAnalyzer analyzer;
        analyzer.analyze(argv[1]);
        analyzer.print_report();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}