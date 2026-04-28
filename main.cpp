/*
    Avaliação 2 - AEDS2
    Alunos:
    - Rafael Eustáquio Pinto
    - Daniel Cristo
    - Arthur de Brito Silva
*/

#include <cctype>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

const int NUM_CHARS_IN_KEY = 16;

struct Reference {
    int line;
    int column;
};

// Representa uma palavra padronizada de 16 bytes (128 bits)
struct Key {
    uint8_t caracters[NUM_CHARS_IN_KEY];

    static Key from_string(const std::string& s) {
        Key key;
        for (size_t i = 0; i < NUM_CHARS_IN_KEY; i++) {
            if (i >= s.size())
                key.caracters[i] = ' ';  // Preenche com espaços em branco à direita
            else
                key.caracters[i] = s[i];
        }
        return key;
    }

    bool operator==(const Key& other) const {
        for (int i = 0; i < NUM_CHARS_IN_KEY; i++)
            if (caracters[i] != other.caracters[i]) return false;
        return true;
    }
};

enum class NodeType { INTERNAL,
                      EXTERNAL };

struct PatriciaNode {
    NodeType type;

    // Dados nó interno
    int index;
    PatriciaNode* left;
    PatriciaNode* right;

    // Dados nó externo
    Key key;
    std::vector<Reference> references;

    // Construtor para nó interno
    PatriciaNode(int idx, PatriciaNode* l, PatriciaNode* r) : type(NodeType::INTERNAL), index(idx), left(l), right(r) {}

    // Construtor para nó externo
    PatriciaNode(const Key& k, int line, int column) : type(NodeType::EXTERNAL), index(0), left(nullptr), right(nullptr), key(k) {
        references.push_back({line, column});
    }
};

class Patricia {
   private:
    PatriciaNode* root;

    // Extrai o i-ésimo bit da chave (1 a 128)
    int bit(int i, const Key& key) const {
        if (i < 1 || i > 128) return 0;
        // O índice do caractere é obtido pela divisão inteira (i-1)/8.
        // O deslocamento (bit_offset) inverte a ordem natural do módulo para ler o byte
        // da esquerda (mais significativo) para a direita (menos significativo), para big-endian
        int char_index = (i - 1) / 8;
        int bit_offset = 7 - ((i - 1) % 8);  // Desloca para ler do bit mais significativo para o menos
        return (key.caracters[char_index] >> bit_offset) & 1;
    }

    // Desce na árvore testando os bits indicados pelos nós internos até chegar num nó externo
    PatriciaNode* find_helper(const Key& key, PatriciaNode* node) const {
        if (node == nullptr) return nullptr;
        if (node->type == NodeType::EXTERNAL) return node;

        if (bit(node->index, key) == 0)
            return find_helper(key, node->left);
        else
            return find_helper(key, node->right);
    }

    // Insere o novo nó interno na topologia da árvore e religa os ponteiros
    // Navega recursivamente testando os bits para encontrar o lugar certo pra inserir o novo nó interno
    // Quando encontra um nó testando um bit posterior ao diff_index,
    // injeta o novo nó interno e religa a subárvore subjacente à esquerda ou direita.
    PatriciaNode* insert_internal(PatriciaNode* node, const Key& key, int diff_index, PatriciaNode* ext_node) {
        // Condição de parada -> encontrou uma folha ou um nó com índice maior que o diff_index
        if (node->type == NodeType::EXTERNAL || node->index >= diff_index) {
            if (bit(diff_index, key) == 0) {
                return new PatriciaNode(diff_index, ext_node, node);
            } else {
                return new PatriciaNode(diff_index, node, ext_node);
            }
        }

        // Continua descendo recursivamente para encontrar a posição de inserção
        if (bit(node->index, key) == 0) {
            node->left = insert_internal(node->left, key, diff_index, ext_node);
        } else {
            node->right = insert_internal(node->right, key, diff_index, ext_node);
        }

        return node;
    }

    void destroy(PatriciaNode* node) {
        if (!node) return;

        // Se for nó interno, precisa descer para os filhos antes de deletar a si mesmo
        if (node->type == NodeType::INTERNAL) {
            destroy(node->left);
            destroy(node->right);
        }

        // Deleta o nó atual (seja ele interno após limpar os filhos, ou externo)
        delete node;
    }

   public:
    Patricia() : root(nullptr) {}

    ~Patricia() {
        destroy(root);
    }

    // Retorna a lista de referências ou uma lista vazia caso a palavra não exista
    std::vector<Reference> find(const Key& key) const {
        PatriciaNode* ext = find_helper(key, root);

        if (ext == nullptr) return std::vector<Reference>();

        // Checa se a key armazenada no nó é realmente igual a key buscada
        // só alcançar o nó folha não garante que a palavra buscada existe
        if (ext->key == key) return std::vector<Reference>(ext->references);

        return std::vector<Reference>();
    }

    void insert(const Key& key, int line, int column) {
        PatriciaNode* ext = find_helper(key, root);

        // Árvore vazia
        if (ext == nullptr) {
            root = new PatriciaNode(key, line, column);
            return;
        }

        // Chave já indexada, apenas adiciona a nova referência
        if (key == ext->key) {
            ext->references.push_back({line, column});
            return;
        }

        // Chve nova (colisão) - Identifica o índice (1 a 128) do primeiro bit divergente entre a chave nova e a existente na folha alcançada
        int diff_index = 1;
        while (diff_index <= 128 && bit(diff_index, key) == bit(diff_index, ext->key)) {
            diff_index++;
        }

        PatriciaNode* ext_node = new PatriciaNode(key, line, column);
        root = insert_internal(root, key, diff_index, ext_node);
    }
};

// Função auxiliar para extrair palavras, indexá-las e realizar as buscas exigidas
void processa_arquivo_e_busca(const std::string& nome_arquivo, const std::vector<std::string>& palavras_busca) {
    Patricia arvore;
    std::ifstream arquivo(nome_arquivo);

    if (!arquivo.is_open()) {
        std::cerr << "[ERRO] Nao foi possivel abrir o arquivo: " << nome_arquivo << "\n";
        return;
    }

    std::string linha;
    int numero_linha = 1;

    // Leitura do arquivo
    while (std::getline(arquivo, linha)) {
        std::string palavra_atual = "";
        int coluna_inicio = 0;

        for (size_t i = 0; i < linha.length(); ++i) {
            char c = linha[i];

            if (palavra_atual.empty()) {
                // Buscando o início de uma palavra (obrigatoriamente uma letra)
                if (std::isalpha(static_cast<unsigned char>(c))) {
                    palavra_atual += c;
                    coluna_inicio = i + 1;  // Colunas são indexadas em 1 (foco no usuário)
                }
            } else {
                // Dentro de uma palavra, aceitando letras e dígitos
                if (std::isalnum(static_cast<unsigned char>(c))) {
                    palavra_atual += c;
                } else {
                    // Fim da palavra (encontrou espaço, pontuação, etc.)
                    arvore.insert(Key::from_string(palavra_atual), numero_linha, coluna_inicio);
                    palavra_atual = "";
                }
            }
        }

        // Trata o caso onde a linha termina com uma palavra válida
        if (!palavra_atual.empty()) {
            arvore.insert(Key::from_string(palavra_atual), numero_linha, coluna_inicio);
        }

        numero_linha++;
    }
    arquivo.close();

    // Rotina de Busca e Formatação da Saída
    std::cout << "========================================================\n";
    std::cout << " Resultados da Indexacao: " << nome_arquivo << "\n";
    std::cout << "========================================================\n";

    for (const std::string& query : palavras_busca) {
        std::cout << "Busca por '" << std::left << std::setw(16) << query << "': ";

        std::vector<Reference> resultados = arvore.find(Key::from_string(query));

        if (resultados.empty()) {
            std::cout << "Nao encontrada.\n";
        } else {
            std::cout << resultados.size() << " ocorrencia(s) -> ";
            for (auto it = resultados.begin(); it != resultados.end(); ++it) {
                std::cout << "[L:" << it->line << ", C:" << it->column << "]";
                if (std::next(it) != resultados.end()) {
                    std::cout << ", ";
                }
            }
            std::cout << "\n";
        }
    }
    std::cout << "\n";
}

int main() {
    const std::vector<std::string> buscas_exemplo_1 = {
        "trabalho", "computacao", "governo", "educacao",
        "tecnologia", "formacao", "desenvolvimento", "que",
        "informatica", "em", "crise"};

    const std::vector<std::string> buscas_exemplo_2 = {
        "sociedade", "software", "ideia", "pessoa",
        "Informatica", "etica", "muito", "ciencia",
        "computacao", "que", "area", "moral"};

    // Processamento sequencial
    processa_arquivo_e_busca("exemplo1.txt", buscas_exemplo_1);
    processa_arquivo_e_busca("exemplo2.txt", buscas_exemplo_2);

    return 0;
}