#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <fstream>
#include <curl/curl.h>
#include <filesystem>
#include <atomic>
#include <sstream>

namespace fs = std::filesystem;

class ParallelDownloader {
public:
    ParallelDownloader(const std::string& url, int threads = 4)
        : url_(url), num_threads_(threads), content_length_(-1) {}

    bool download(const std::string& output_path) {
        if (!get_file_info()) return false;
        
        fs::create_directory("tmp_chunks");
        chunks_.resize(num_threads_);
        std::vector<std::thread> workers;
        
        // Create download threads
        for (int i = 0; i < num_threads_; ++i) {
            workers.emplace_back(&ParallelDownloader::download_chunk, this, i);
        }

        // Wait for completion
        for (auto& t : workers) t.join();

        // Merge chunks
        if (!merge_chunks(output_path)) return false;

        // Cleanup
        fs::remove_all("tmp_chunks");
        return true;
    }

private:
    struct ChunkRange {
        int64_t start;
        int64_t end;
        std::string path;
    };

    std::string url_;
    int num_threads_;
    int64_t content_length_;
    std::vector<ChunkRange> chunks_;
    std::atomic<int> completed_chunks_{0};
    std::mutex console_mutex_;

    bool get_file_info() {
        CURL* curl = curl_easy_init();
        if (!curl) return false;

        curl_easy_setopt(curl, CURLOPT_URL, url_.c_str());
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);

        if (curl_easy_perform(curl) != CURLE_OK) {
            curl_easy_cleanup(curl);
            return false;
        }

        curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &content_length_);
        curl_easy_cleanup(curl);

        if (content_length_ <= 0) return false;

        // Calculate chunk ranges
        const int64_t chunk_size = content_length_ / num_threads_;
        for (int i = 0; i < num_threads_; ++i) {
            ChunkRange cr;
            cr.start = i * chunk_size;
            cr.end = (i == num_threads_ - 1) ? content_length_ - 1 : cr.start + chunk_size - 1;
            cr.path = "tmp_chunks/part_" + std::to_string(i);
            chunks_[i] = cr;
        }

        return true;
    }

    static size_t write_data(void* ptr, size_t size, size_t nmemb, void* stream) {
        std::ofstream* out = static_cast<std::ofstream*>(stream);
        size_t written = out->write(static_cast<char*>(ptr), size * nmemb).tellp();
        return written;
    }

    void download_chunk(int chunk_id) {
        CURL* curl = curl_easy_init();
        if (!curl) return;

        const auto& chunk = chunks_[chunk_id];
        std::ofstream out(chunk.path, std::ios::binary);
        if (!out.is_open()) {
            curl_easy_cleanup(curl);
            return;
        }

        std::string range = std::to_string(chunk.start) + "-" + std::to_string(chunk.end);
        
        curl_easy_setopt(curl, CURLOPT_URL, url_.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_data);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &out);
        curl_easy_setopt(curl, CURLOPT_RANGE, range.c_str());
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_PROGRESSFUNCTION, progress_callback);
        curl_easy_setopt(curl, CURLOPT_PROGRESSDATA, &chunk_id);

        CURLcode res = curl_easy_perform(curl);
        out.close();

        if (res != CURLE_OK) {
            std::lock_guard<std::mutex> lock(console_mutex_);
            std::cerr << "Error downloading chunk " << chunk_id << ": "
                      << curl_easy_strerror(res) << std::endl;
        }

        completed_chunks_++;
        print_progress();
        curl_easy_cleanup(curl);
    }

    static int progress_callback(void* clientp, curl_off_t dltotal, curl_off_t dlnow,
                                curl_off_t ultotal, curl_off_t ulnow) {
        int chunk_id = *static_cast<int*>(clientp);
        if (dltotal > 0) {
            double progress = static_cast<double>(dlnow) / dltotal * 100;
            std::cout << "Chunk " << chunk_id << ": " 
                      << std::fixed << std::setprecision(1) << progress << "%\r";
        }
        return 0;
    }

    void print_progress() {
        std::lock_guard<std::mutex> lock(console_mutex_);
        float progress = static_cast<float>(completed_chunks_) / num_threads_ * 100;
        std::cout << "Overall progress: " << std::fixed << std::setprecision(1)
                  << progress << "% (" << completed_chunks_ << "/" 
                  << num_threads_ << " chunks)" << std::endl;
    }

    bool merge_chunks(const std::string& output_path) {
        std::ofstream output(output_path, std::ios::binary);
        if (!output.is_open()) return false;

        for (int i = 0; i < num_threads_; ++i) {
            std::ifstream input(chunks_[i].path, std::ios::binary);
            if (!input.is_open()) return false;

            output << input.rdbuf();
            input.close();
        }
        output.close();
        return true;
    }
};

int main(int argc, char* argv[]) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <URL> <output_file>\n";
        return 1;
    }

    ParallelDownloader downloader(argv[1], 4); // Use 4 threads
    if (downloader.download(argv[2])) {
        std::cout << "Download completed successfully!\n";
    } else {
        std::cerr << "Download failed!\n";
    }

    curl_global_cleanup();
    return 0;
}