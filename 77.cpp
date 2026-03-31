#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <memory>
#include <zlib.h>

const size_t CHUNK_SIZE = 16384;

class ZlibException : public std::exception {
public:
    ZlibException(const std::string& msg, int code) : 
        message(msg + " (code: " + std::to_string(code) + ")") {}
    
    const char* what() const noexcept override {
        return message.c_str();
    }

private:
    std::string message;
};

void compress_file(const std::string& input_path, 
                  const std::string& output_path, 
                  int level = Z_DEFAULT_COMPRESSION) {
    std::ifstream input(input_path, std::ios::binary);
    std::ofstream output(output_path, std::ios::binary);
    
    if (!input) throw std::runtime_error("Cannot open input file");
    if (!output) throw std::runtime_error("Cannot open output file");

    z_stream zs = {0};
    if (deflateInit(&zs, level) != Z_OK) {
        throw ZlibException("deflateInit failed", zs.avail_in);
    }

    std::unique_ptr<unsigned char[]> in_buf(new unsigned char[CHUNK_SIZE]);
    std::unique_ptr<unsigned char[]> out_buf(new unsigned char[CHUNK_SIZE]);

    int flush;
    do {
        input.read(reinterpret_cast<char*>(in_buf.get()), CHUNK_SIZE);
        zs.avail_in = static_cast<uInt>(input.gcount());
        flush = input.eof() ? Z_FINISH : Z_NO_FLUSH;
        zs.next_in = in_buf.get();

        do {
            zs.avail_out = CHUNK_SIZE;
            zs.next_out = out_buf.get();
            
            int ret = deflate(&zs, flush);
            if (ret == Z_STREAM_ERROR) {
                deflateEnd(&zs);
                throw ZlibException("deflate failed", ret);
            }

            size_t have = CHUNK_SIZE - zs.avail_out;
            output.write(reinterpret_cast<char*>(out_buf.get()), have);
        } while (zs.avail_out == 0);
    } while (flush != Z_FINISH);

    deflateEnd(&zs);
}

void decompress_file(const std::string& input_path, 
                    const std::string& output_path) {
    std::ifstream input(input_path, std::ios::binary);
    std::ofstream output(output_path, std::ios::binary);
    
    if (!input) throw std::runtime_error("Cannot open input file");
    if (!output) throw std::runtime_error("Cannot open output file");

    z_stream zs = {0};
    if (inflateInit(&zs) != Z_OK) {
        throw ZlibException("inflateInit failed", zs.avail_in);
    }

    std::unique_ptr<unsigned char[]> in_buf(new unsigned char[CHUNK_SIZE]);
    std::unique_ptr<unsigned char[]> out_buf(new unsigned char[CHUNK_SIZE]);

    int ret;
    do {
        input.read(reinterpret_cast<char*>(in_buf.get()), CHUNK_SIZE);
        zs.avail_in = static_cast<uInt>(input.gcount());
        if (zs.avail_in == 0) break;
        zs.next_in = in_buf.get();

        do {
            zs.avail_out = CHUNK_SIZE;
            zs.next_out = out_buf.get();
            
            ret = inflate(&zs, Z_NO_FLUSH);
            if (ret == Z_DATA_ERROR || ret == Z_MEM_ERROR) {
                inflateEnd(&zs);
                throw ZlibException("inflate failed", ret);
            }

            size_t have = CHUNK_SIZE - zs.avail_out;
            output.write(reinterpret_cast<char*>(out_buf.get()), have);
        } while (zs.avail_out == 0);
    } while (ret != Z_STREAM_END);

    inflateEnd(&zs);
}

void print_usage() {
    std::cout << "Usage:\n"
              << "  compress: -c [input] [output] [-l level]\n"
              << "  decompress: -d [input] [output]\n"
              << "Compression levels: 0 (none) to 9 (max)\n";
}

int main(int argc, char* argv[]) {
    try {
        if (argc < 4) {
            print_usage();
            return 1;
        }

        std::string mode(argv[1]);
        std::string input(argv[2]);
        std::string output(argv[3]);
        int level = Z_DEFAULT_COMPRESSION;

        if (mode == "-c") {
            if (argc > 4 && std::string(argv[4]) == "-l") {
                level = std::stoi(argv[5]);
                level = std::max(0, std::min(9, level));
            }
            compress_file(input, output, level);
            std::cout << "Compression successful\n";
        }
        else if (mode == "-d") {
            decompress_file(input, output);
            std::cout << "Decompression successful\n";
        }
        else {
            print_usage();
            return 1;
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}