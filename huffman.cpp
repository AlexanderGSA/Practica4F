#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <memory>
#include <cstdint>
#include <string>
#include <iomanip>
#include <chrono>

struct HuffmanNode {
    uint8_t character;
    uint64_t frequency;
    std::shared_ptr<HuffmanNode> left;
    std::shared_ptr<HuffmanNode> right;

    HuffmanNode(uint8_t ch, uint64_t freq)
        : character(ch), frequency(freq), left(nullptr), right(nullptr) {}

    // Corrección del bug del código base: validar nullptr en l y r
    HuffmanNode(std::shared_ptr<HuffmanNode> l, std::shared_ptr<HuffmanNode> r)
        : character(0),
          frequency((l ? l->frequency : 0) + (r ? r->frequency : 0)),
          left(l),
          right(r) {}

    bool is_leaf() const { return !left && !right; }
};

struct NodeComparator {
    bool operator()(const std::shared_ptr<HuffmanNode>& a,
                    const std::shared_ptr<HuffmanNode>& b) const {
        return a->frequency > b->frequency; // Min-heap
    }
};

// ---------------- BitWriter / BitReader ----------------

class BitWriter {
    std::ostream& out;
    uint8_t buffer = 0;
    int bit_count = 0;

public:
    explicit BitWriter(std::ostream& os) : out(os) {}

    void write_bit(uint8_t bit) {
        buffer = static_cast<uint8_t>((buffer << 1) | (bit & 1));
        bit_count++;
        if (bit_count == 8) {
            out.put(static_cast<char>(buffer));
            buffer = 0;
            bit_count = 0;
        }
    }

    void write_byte(uint8_t byte) {
        for (int i = 7; i >= 0; --i) {
            write_bit((byte >> i) & 1);
        }
    }

    void write_bits(const std::string& bits) {
        for (char c : bits) {
            write_bit(c == '1' ? 1 : 0);
        }
    }

    void flush() {
        if (bit_count > 0) {
            buffer = static_cast<uint8_t>(buffer << (8 - bit_count)); // Padding con ceros
            out.put(static_cast<char>(buffer));
            buffer = 0;
            bit_count = 0;
        }
    }
};

class BitReader {
    std::istream& in;
    uint8_t buffer = 0;
    int bit_count = 0;

public:
    explicit BitReader(std::istream& is) : in(is) {}

    bool read_bit(uint8_t& bit) {
        if (bit_count == 0) {
            char c;
            if (!in.get(c)) return false;
            buffer = static_cast<uint8_t>(c);
            bit_count = 8;
        }
        bit = (buffer >> (bit_count - 1)) & 1;
        bit_count--;
        return true;
    }

    bool read_byte(uint8_t& byte) {
        byte = 0;
        for (int i = 0; i < 8; ++i) {
            uint8_t b = 0;
            if (!read_bit(b)) return false;
            byte = static_cast<uint8_t>((byte << 1) | b);
        }
        return true;
    }
};

// ---------------- Árbol y Serialización (Opción B: Preorden) ----------------

std::shared_ptr<HuffmanNode> build_huffman_tree(const std::vector<uint64_t>& frequencies) {
    std::priority_queue<std::shared_ptr<HuffmanNode>,
                        std::vector<std::shared_ptr<HuffmanNode>>,
                        NodeComparator> min_heap;

    for (int i = 0; i < 256; ++i) {
        if (frequencies[i] > 0) {
            min_heap.push(std::make_shared<HuffmanNode>(static_cast<uint8_t>(i), frequencies[i]));
        }
    }

    if (min_heap.empty()) return nullptr;

    // Caso borde: 1 solo símbolo único (ej. 10^7 'A's)
    if (min_heap.size() == 1) {
        auto single = min_heap.top();
        min_heap.pop();
        return std::make_shared<HuffmanNode>(single, nullptr);
    }

    while (min_heap.size() > 1) {
        auto left = min_heap.top(); min_heap.pop();
        auto right = min_heap.top(); min_heap.pop();
        min_heap.push(std::make_shared<HuffmanNode>(left, right));
    }
    return min_heap.top();
}

void build_codes(const std::shared_ptr<HuffmanNode>& node,
                 const std::string& prefix,
                 std::vector<std::string>& codes) {
    if (!node) return;
    if (node->is_leaf()) {
        codes[node->character] = prefix.empty() ? "0" : prefix;
        return;
    }
    build_codes(node->left, prefix + "0", codes);
    build_codes(node->right, prefix + "1", codes);
}

void serialize_tree(const std::shared_ptr<HuffmanNode>& node, BitWriter& writer) {
    if (!node) return;
    if (node->is_leaf()) {
        writer.write_bit(1);
        writer.write_byte(node->character);
    } else {
        writer.write_bit(0);
        serialize_tree(node->left, writer);
        if (node->right) {
            serialize_tree(node->right, writer);
        } else {
            // Marcador para el caso borde de 1 solo símbolo
            writer.write_bit(1);
            writer.write_byte(node->left->character);
        }
    }
}

std::shared_ptr<HuffmanNode> deserialize_tree(BitReader& reader) {
    uint8_t flag = 0;
    if (!reader.read_bit(flag)) return nullptr;
    if (flag == 1) {
        uint8_t ch = 0;
        if (!reader.read_byte(ch)) return nullptr;
        return std::make_shared<HuffmanNode>(ch, 0);
    }
    auto left = deserialize_tree(reader);
    auto right = deserialize_tree(reader);
    return std::make_shared<HuffmanNode>(left, right);
}

// ---------------- Compresión y Descompresión ----------------

bool compress_file(const std::string& input_path, const std::string& output_path) {
    std::ifstream in(input_path, std::ios::binary);
    if (!in) return false;

    std::vector<uint64_t> freq(256, 0);
    uint64_t original_size = 0;
    char c;
    while (in.get(c)) {
        freq[static_cast<uint8_t>(c)]++;
        original_size++;
    }

    std::ofstream out(output_path, std::ios::binary);
    if (!out) return false;

    // Cabecera: tamaño original en 64 bits (elimina el Padding Trap)
    out.write(reinterpret_cast<const char*>(&original_size), sizeof(original_size));
    if (original_size == 0) return true;

    auto root = build_huffman_tree(freq);
    std::vector<std::string> codes(256);
    build_codes(root, "", codes);

    BitWriter writer(out);
    serialize_tree(root, writer);

    in.clear();
    in.seekg(0);
    while (in.get(c)) {
        writer.write_bits(codes[static_cast<uint8_t>(c)]);
    }
    writer.flush();
    return true;
}

bool decompress_file(const std::string& input_path, const std::string& output_path) {
    std::ifstream in(input_path, std::ios::binary);
    if (!in) return false;

    uint64_t original_size = 0;
    if (!in.read(reinterpret_cast<char*>(&original_size), sizeof(original_size))) return false;

    std::ofstream out(output_path, std::ios::binary);
    if (!out) return false;
    if (original_size == 0) return true;

    BitReader reader(in);
    auto root = deserialize_tree(reader);
    if (!root) return false;

    uint64_t written = 0;
    auto curr = root;
    while (written < original_size) {
        uint8_t bit = 0;
        if (!reader.read_bit(bit)) break;
        curr = (bit == 0) ? curr->left : curr->right;
        if (curr->is_leaf()) {
            out.put(static_cast<char>(curr->character));
            written++;
            curr = root;
        }
    }
    return written == original_size;
}

uint64_t file_size(const std::string& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    return f ? static_cast<uint64_t>(f.tellg()) : 0;
}

bool files_equal(const std::string& p1, const std::string& p2) {
    std::ifstream f1(p1, std::ios::binary);
    std::ifstream f2(p2, std::ios::binary);
    char c1, c2;
    while (f1.get(c1)) {
        if (!f2.get(c2) || c1 != c2) return false;
    }
    return !f2.get(c2);
}

void run_benchmark(const std::string& label, const std::string& path) {
    std::string comp = path + ".huf";
    std::string decomp = path + ".dec";

    auto t0 = std::chrono::high_resolution_clock::now();
    compress_file(path, comp);
    auto t1 = std::chrono::high_resolution_clock::now();
    decompress_file(comp, decomp);
    auto t2 = std::chrono::high_resolution_clock::now();

    uint64_t orig_b = file_size(path);
    uint64_t comp_b = file_size(comp);
    double ratio = orig_b > 0 ? (static_cast<double>(comp_b) / orig_b) * 100.0 : 0.0;
    double ms_c = std::chrono::duration<double, std::milli>(t1 - t0).count();
    double ms_d = std::chrono::duration<double, std::milli>(t2 - t1).count();
    bool ok = files_equal(path, decomp);

    std::cout << "[" << label << "]\n"
              << "  Original   : " << orig_b << " bytes\n"
              << "  Comprimido : " << comp_b << " bytes\n"
              << "  Ratio      : " << std::fixed << std::setprecision(2) << ratio << " %\n"
              << "  Tiempos    : comp=" << ms_c << " ms | decomp=" << ms_d << " ms\n"
              << "  Integridad : " << (ok ? "OK (identico byte a byte)" : "ERROR") << "\n\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "Uso:\n"
                  << "  " << argv[0] << " -c <entrada> <salida.huf>\n"
                  << "  " << argv[0] << " -d <entrada.huf> <salida>\n"
                  << "  " << argv[0] << " -b <archivo_texto> <archivo_binario>\n";
        return 0;
    }

    std::string mode = argv[1];
    if (mode == "-c" && argc == 4) {
        return compress_file(argv[2], argv[3]) ? 0 : 1;
    } else if (mode == "-d" && argc == 4) {
        return decompress_file(argv[2], argv[3]) ? 0 : 1;
    } else if (mode == "-b" && argc == 4) {
        // Genera automáticamente el archivo homogéneo de 10^7 'A's
        const std::string homo_path = "homogeneo_10M.txt";
        {
            std::ofstream out(homo_path, std::ios::binary);
            std::string chunk(100000, 'A');
            for (int i = 0; i < 100; ++i) out.write(chunk.data(), chunk.size());
        }
        run_benchmark("A. Texto estructurado", argv[2]);
        run_benchmark("B. Binario comprimido", argv[3]);
        run_benchmark("C. Homogeneo 10^7 'A'", homo_path);
        return 0;
    }
    return 1;
}