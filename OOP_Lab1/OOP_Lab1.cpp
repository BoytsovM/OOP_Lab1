// вариант 3.

#include <cstddef>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#define NOMINMAX
#include <windows.h>


namespace {

int g_failed = 0;

void check(bool ok, const std::string& title) {
    if (ok) {
        std::cout << "  ok   " << title << "\n";
    } else {
        std::cout << "  FAIL " << title << "\n";
        ++g_failed;
    }
}

template <typename Fn>
void check_throws(Fn fn, const std::string& title) {
    try {
        fn();
    } catch (const std::exception&) {
        std::cout << "  ok   " << title << "\n";
        return;
    }
    std::cout << "  FAIL " << title << "\n";
    ++g_failed;
}

}  

class Path {
public:
    Path() = default;

    explicit Path(std::string part) {
        add_part(std::move(part));
    }

    Path operator/(const Path& other) const {
        Path result = *this;
        for (std::size_t i = 0; i < other._parts.size(); ++i) {
            result._parts.push_back(other._parts[i]);
        }
        return result;
    }

    Path operator/(const std::string& part) const {
        Path result = *this;
        result.add_part(part);
        return result;
    }

    bool operator==(const Path& other) const {
        return _parts == other._parts;
    }

    bool operator!=(const Path& other) const {
        return !(*this == other);
    }

    bool empty() const {
        return _parts.empty();
    }

    std::size_t part_count() const {
        return _parts.size();
    }

    const std::string& part_at(std::size_t index) const {
        return _parts.at(index);
    }

    Path parent() const {
        if (_parts.empty()) {
            throw std::runtime_error("у пустого пути нет родителя");
        }
        Path result;
        for (std::size_t i = 0; i + 1 < _parts.size(); ++i) {
            result._parts.push_back(_parts[i]);
        }
        return result;
    }

    const std::string& filename() const {
        if (_parts.empty()) {
            throw std::runtime_error("у пустого пути нет имени");
        }
        return _parts.back();
    }

    std::string str() const {
        if (_parts.empty()) {
            return "/";
        }
        std::string text;
        for (std::size_t i = 0; i < _parts.size(); ++i) {
            if (i > 0) {
                text += '/';
            }
            text += _parts[i];
        }
        return text;
    }

private:
    std::vector<std::string> _parts;

    void add_part(std::string part) {
        if (part.empty()) {
            throw std::runtime_error("пустое имя в пути");
        }
        if (part.find('/') != std::string::npos || part.find('\\') != std::string::npos) {
            throw std::runtime_error("имя в пути не должно содержать / или \\");
        }
        _parts.push_back(std::move(part));
    }
};

std::ostream& operator<<(std::ostream& out, const Path& path) {
    out << path.str();
    return out;
}

class Directory;

class FsNode {
    friend class Directory;

public:
    explicit FsNode(std::string name)
        : _name(std::move(name)), _parent(nullptr) {
        if (_name.empty()) {
            throw std::runtime_error("пустое имя элемента");
        }
        if (_name.find('/') != std::string::npos || _name.find('\\') != std::string::npos) {
            throw std::runtime_error("имя элемента не должно содержать / или \\");
        }
    }

    virtual ~FsNode() = default;

    FsNode(const FsNode&) = delete;
    FsNode& operator=(const FsNode&) = delete;

    const std::string& name() const {
        return _name;
    }

    FsNode* parent() const {
        return _parent;
    }

    virtual std::size_t size() const = 0;
    virtual std::string describe() const = 0;
    virtual void print(std::ostream& out, int indent) const = 0;

private:
    std::string _name;
    FsNode* _parent;

    void set_parent(FsNode* parent) {
        _parent = parent;
    }
};

class File : public FsNode {
public:
    File(std::string name, std::string content)
        : FsNode(std::move(name)), _content(std::move(content)) {}

    std::size_t size() const override {
        return _content.size();
    }

    std::string describe() const override {
        return name() + " [файл, " + std::to_string(size()) + " байт]";
    }

    void print(std::ostream& out, int indent) const override {
        for (int i = 0; i < indent; ++i) {
            out << ' ';
        }
        out << name() << " (" << size() << ")\n";
    }

    const std::string& content() const {
        return _content;
    }

private:
    std::string _content;
};

class Directory : public FsNode {
public:
    explicit Directory(std::string name) : FsNode(std::move(name)) {}

    std::size_t size() const override {
        std::size_t total = 0;
        for (std::size_t i = 0; i < _children.size(); ++i) {
            total += _children[i]->size();
        }
        return total;
    }

    std::string describe() const override {
        return name() + " [каталог, детей: " + std::to_string(_children.size()) + "]";
    }

    void print(std::ostream& out, int indent) const override {
        for (int i = 0; i < indent; ++i) {
            out << ' ';
        }
        out << name() << "/\n";
        for (std::size_t i = 0; i < _children.size(); ++i) {
            _children[i]->print(out, indent + 2);
        }
    }

    std::size_t child_count() const {
        return _children.size();
    }

    FsNode* find_child(const std::string& child_name) const {
        for (std::size_t i = 0; i < _children.size(); ++i) {
            if (_children[i]->name() == child_name) {
                return _children[i].get();
            }
        }
        return nullptr;
    }

    void add(std::unique_ptr<FsNode> node) {
        if (!node) {
            throw std::runtime_error("нельзя добавить пустой элемент");
        }
        if (find_child(node->name()) != nullptr) {
            throw std::runtime_error("имя уже занято: " + node->name());
        }
        for (FsNode* current = this; current != nullptr; current = current->parent()) {
            if (current == node.get()) {
                throw std::runtime_error("нельзя поместить каталог внутрь себя");
            }
        }
        node->set_parent(this);
        _children.push_back(std::move(node));
    }

    void remove_child(const std::string& child_name) {
        take_child(child_name);
    }

    std::unique_ptr<FsNode> take_child(const std::string& child_name) {
        for (auto it = _children.begin(); it != _children.end(); ++it) {
            if ((*it)->name() == child_name) {
                std::unique_ptr<FsNode> taken = std::move(*it);
                _children.erase(it);
                taken->set_parent(nullptr);
                return taken;
            }
        }
        throw std::runtime_error("в каталоге нет элемента: " + child_name);
    }

private:
    std::vector<std::unique_ptr<FsNode>> _children;
};

class FileSystem {
public:
    FileSystem() : _root(std::make_unique<Directory>("root")) {}

    FsNode* find(const Path& path) {
        return resolve(path);
    }

    void create_file(const Path& path, const std::string& content) {
        Directory* parent = require_parent(path);
        parent->add(std::make_unique<File>(path.filename(), content));
    }

    void create_directory(const Path& path) {
        Directory* parent = require_parent(path);
        parent->add(std::make_unique<Directory>(path.filename()));
    }

    void remove(const Path& path) {
        if (path.empty()) {
            throw std::runtime_error("нельзя удалить корень");
        }
        FsNode* node = resolve(path);
        if (node == nullptr) {
            throw std::runtime_error("элемент не найден: " + path.str());
        }
        Directory* parent = dynamic_cast<Directory*>(node->parent());
        if (parent == nullptr) {
            throw std::runtime_error("нельзя удалить корень");
        }
        parent->remove_child(node->name());
    }

    void move(const Path& from, const Path& to_directory) {
        if (from.empty()) {
            throw std::runtime_error("нельзя переместить корень");
        }
        FsNode* source = resolve(from);
        if (source == nullptr) {
            throw std::runtime_error("элемент не найден: " + from.str());
        }
        FsNode* dest_node = resolve(to_directory);
        if (dest_node == nullptr) {
            throw std::runtime_error("каталог назначения не найден: " + to_directory.str());
        }
        Directory* dest = dynamic_cast<Directory*>(dest_node);
        if (dest == nullptr) {
            throw std::runtime_error("назначение не является каталогом: " + to_directory.str());
        }
        for (FsNode* current = dest; current != nullptr; current = current->parent()) {
            if (current == source) {
                throw std::runtime_error("нельзя переместить каталог внутрь себя или своего потомка");
            }
        }
        if (dest->find_child(source->name()) != nullptr) {
            throw std::runtime_error("в каталоге назначения уже есть имя " + source->name());
        }
        Directory* source_parent = dynamic_cast<Directory*>(source->parent());
        if (source_parent == nullptr) {
            throw std::runtime_error("нельзя переместить корень");
        }

        std::unique_ptr<FsNode> taken = source_parent->take_child(source->name());
        dest->add(std::move(taken));
    }

    std::size_t size_of(const Path& path) {
        FsNode* node = resolve(path);
        if (node == nullptr) {
            throw std::runtime_error("элемент не найден: " + path.str());
        }
        return node->size();
    }

    void print(std::ostream& out) const {
        _root->print(out, 0);
    }

    const std::string& root_name() const {
        return _root->name();
    }

private:
    std::unique_ptr<Directory> _root;

    FsNode* resolve(const Path& path) {
        FsNode* current = _root.get();
        for (std::size_t i = 0; i < path.part_count(); ++i) {
            Directory* dir = dynamic_cast<Directory*>(current);
            if (dir == nullptr) {
                return nullptr;
            }
            current = dir->find_child(path.part_at(i));
            if (current == nullptr) {
                return nullptr;
            }
        }
        return current;
    }

    Directory* require_parent(const Path& path) {
        if (path.empty()) {
            throw std::runtime_error("нельзя создать элемент вместо корня");
        }
        FsNode* parent_node = resolve(path.parent());
        if (parent_node == nullptr) {
            throw std::runtime_error("родительский каталог не найден: " + path.parent().str());
        }
        Directory* parent = dynamic_cast<Directory*>(parent_node);
        if (parent == nullptr) {
            throw std::runtime_error("родитель не является каталогом: " + path.parent().str());
        }
        return parent;
    }
};

template <typename T>
class Tree {
public:
    class Node {
        friend class Tree;

    public:
        const T& value() const {
            return _value;
        }

        Node* parent() const {
            return _parent;
        }

        std::size_t child_count() const {
            return _children.size();
        }

        Node* child(std::size_t index) const {
            return _children.at(index).get();
        }

    private:
        Node(T value, Node* parent)
            : _value(std::move(value)), _parent(parent) {}

        Node* add(T value) {
            std::unique_ptr<Node> child(new Node(std::move(value), this));
            Node* raw = child.get();
            _children.push_back(std::move(child));
            return raw;
        }

        void remove_child(Node* child) {
            for (auto it = _children.begin(); it != _children.end(); ++it) {
                if (it->get() == child) {
                    _children.erase(it);
                    return;
                }
            }
            throw std::runtime_error("узел не является ребёнком этого узла");
        }

        T _value;
        Node* _parent;
        std::vector<std::unique_ptr<Node>> _children;
    };

    explicit Tree(T root_value)
        : _root(std::unique_ptr<Node>(new Node(std::move(root_value), nullptr))) {}

    Node* root() const {
        return _root.get();
    }

    Node* add_child(Node* parent, T value) {
        if (parent == nullptr || !owns(parent)) {
            throw std::runtime_error("родитель не принадлежит этому дереву");
        }
        return parent->add(std::move(value));
    }

    void remove_leaf(Node* node) {
        if (node == nullptr || !owns(node)) {
            throw std::runtime_error("узел не принадлежит этому дереву");
        }
        if (node == _root.get()) {
            throw std::runtime_error("нельзя удалить корень");
        }
        if (node->child_count() != 0) {
            throw std::runtime_error("нельзя удалить узел, у которого есть потомки");
        }
        node->parent()->remove_child(node);
    }

    std::vector<Node*> children(Node* node) const {
        require_owned(node);
        std::vector<Node*> result;
        for (std::size_t i = 0; i < node->child_count(); ++i) {
            result.push_back(node->child(i));
        }
        return result;
    }

    std::vector<Node*> descendants(Node* node) const {
        require_owned(node);
        std::vector<Node*> result;
        collect_descendants(node, result);
        return result;
    }

    std::vector<Node*> path_from_root(Node* node) const {
        require_owned(node);
        std::vector<Node*> result;
        collect_path(node, result);
        return result;
    }

    Node* common_ancestor(Node* left, Node* right) const {
        std::vector<Node*> left_path = path_from_root(left);
        std::vector<Node*> right_path = path_from_root(right);
        Node* last = nullptr;
        std::size_t i = 0;
        while (i < left_path.size() && i < right_path.size() && left_path[i] == right_path[i]) {
            last = left_path[i];
            ++i;
        }
        return last;
    }

    template <typename Show>
    void print(std::ostream& out, Show show) const {
        print_node(out, _root.get(), 0, show);
    }

private:
    std::unique_ptr<Node> _root;

    bool owns(Node* node) const {
        Node* current = node;
        while (current != nullptr) {
            if (current == _root.get()) {
                return true;
            }
            current = current->parent();
        }
        return false;
    }

    void require_owned(Node* node) const {
        if (node == nullptr || !owns(node)) {
            throw std::runtime_error("узел не принадлежит этому дереву");
        }
    }

    void collect_descendants(Node* node, std::vector<Node*>& out) const {
        for (std::size_t i = 0; i < node->child_count(); ++i) {
            Node* child = node->child(i);
            out.push_back(child);
            collect_descendants(child, out);
        }
    }

    void collect_path(Node* node, std::vector<Node*>& out) const {
        if (node->parent() != nullptr) {
            collect_path(node->parent(), out);
        }
        out.push_back(node);
    }

    template <typename Show>
    void print_node(std::ostream& out, Node* node, int indent, Show show) const {
        for (int i = 0; i < indent; ++i) {
            out << ' ';
        }
        out << show(node->value()) << "\n";
        for (std::size_t i = 0; i < node->child_count(); ++i) {
            print_node(out, node->child(i), indent + 2, show);
        }
    }
};


struct VersionData {
    int id;
    std::string title;
};

namespace {

std::string format_version(const VersionData& version) {
    return std::to_string(version.id) + ": " + version.title;
}

bool same_ids(const std::vector<VersionData>& items, const std::vector<int>& ids) {
    if (items.size() != ids.size()) {
        return false;
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i].id != ids[i]) {
            return false;
        }
    }
    return true;
}

}  

class VersionHistory {
public:
    VersionHistory(int root_id, std::string root_title)
        : _tree(VersionData{root_id, std::move(root_title)}) {}

    void add_version(int parent_id, int id, std::string title) {
        if (find_node(id) != nullptr) {
            throw std::runtime_error("версия с id " + std::to_string(id) + " уже есть");
        }
        Node* parent = require_node(parent_id);
        _tree.add_child(parent, VersionData{id, std::move(title)});
    }

    VersionData version(int id) const {
        return require_node(id)->value();
    }

    std::vector<VersionData> children(int id) const {
        return values_of(_tree.children(require_node(id)));
    }

    std::vector<VersionData> descendants(int id) const {
        return values_of(_tree.descendants(require_node(id)));
    }

    std::vector<VersionData> path(int id) const {
        return values_of(_tree.path_from_root(require_node(id)));
    }

    VersionData common_ancestor(int left_id, int right_id) const {
        Node* left = require_node(left_id);
        Node* right = require_node(right_id);
        return _tree.common_ancestor(left, right)->value();
    }

    void remove_version(int id) {
        _tree.remove_leaf(require_node(id));
    }

    void print(std::ostream& out) const {
        _tree.print(out, format_version);
    }

private:
    using Node = Tree<VersionData>::Node;

    Tree<VersionData> _tree;

    Node* find_node(int id) const {
        return find_node_rec(_tree.root(), id);
    }

    Node* find_node_rec(Node* node, int id) const {
        if (node->value().id == id) {
            return node;
        }
        for (std::size_t i = 0; i < node->child_count(); ++i) {
            Node* found = find_node_rec(node->child(i), id);
            if (found != nullptr) {
                return found;
            }
        }
        return nullptr;
    }

    Node* require_node(int id) const {
        Node* node = find_node(id);
        if (node == nullptr) {
            throw std::runtime_error("версия " + std::to_string(id) + " не найдена");
        }
        return node;
    }

    static std::vector<VersionData> values_of(const std::vector<Node*>& nodes) {
        std::vector<VersionData> result;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            result.push_back(nodes[i]->value());
        }
        return result;
    }
};

namespace {

void test_path() {
    std::cout << "\nPath\n";

    Path home("home");
    Path docs = home / "docs";
    Path report = docs / Path("report.txt");

    check(home.str() == "home", "operator/ не меняет левый путь");
    check(docs.str() == "home/docs", "Path / string");
    check(report.str() == "home/docs/report.txt", "Path / Path");
    check(home == Path("home"), "равные пути");
    check(home != docs, "разные пути");
    check(!(home != Path("home")), "operator!= для равных путей");

    Path empty;
    Path same = home / empty;
    check(same == home, "пустой путь справа ничего не добавляет");
    check(empty.str() == "/", "пустой путь печатается как /");
    check(report.filename() == "report.txt", "имя последнего элемента");
    check(report.parent() == docs, "родительский путь");
    check(home.parent().empty(), "родитель одного имени — пустой путь");

    check_throws([] { Path(""); }, "пустое имя в конструкторе");
    check_throws([] { Path("a/b"); }, "слэш внутри одного имени");
    check_throws([] { Path("home") / ""; }, "пустая добавка через operator/");
    check_throws([] { Path("home") / "a/b"; }, "слэш в добавке");
    check_throws([] { Path().filename(); }, "у пустого пути нет имени файла");
    check_throws([] { Path().parent(); }, "у пустого пути нет родителя");
}

void test_filesystem() {
    std::cout << "\nФайловая система\n";

    FileSystem fs;
    check(fs.find(Path()) != nullptr, "пустой путь — это корень");
    check(fs.root_name() == "root", "имя корня");
    check(fs.size_of(Path()) == 0, "пустой корень имеет размер 0");

    fs.create_directory(Path("docs"));
    fs.create_directory(Path("docs") / "lab");
    fs.create_file(Path("docs") / "lab" / "main.txt", "abc");
    fs.create_file(Path("docs") / "readme.txt", "hello");
    fs.create_file(Path("notes.txt"), "x");

    check(fs.size_of(Path("docs") / "lab" / "main.txt") == 3, "размер файла = длина содержимого");
    check(fs.size_of(Path("docs") / "lab") == 3, "размер каталога складывается из файлов");
    check(fs.size_of(Path("docs")) == 8, "вложенные файлы входят в размер");
    check(fs.size_of(Path()) == 9, "размер корня включает все файлы");

    FsNode* main_file = fs.find(Path("docs") / "lab" / "main.txt");
    check(main_file != nullptr && dynamic_cast<File*>(main_file) != nullptr, "глубокий поиск файла");
    check(fs.find(Path("docs") / "nope") == nullptr, "поиск отсутствующего элемента");
    check(fs.find(Path("docs") / "readme.txt" / "inside") == nullptr, "путь сквозь файл не находится");

    File* as_file = dynamic_cast<File*>(main_file);
    check(as_file != nullptr && as_file->content() == "abc", "содержимое файла сохранилось");
    check(main_file->describe().find("файл") != std::string::npos, "текстовое представление файла");

    Directory* docs = dynamic_cast<Directory*>(fs.find(Path("docs")));
    check(docs != nullptr && docs->find_child("readme.txt") != nullptr, "поиск непосредственного ребёнка");
    check(docs->find_child("missing") == nullptr, "непосредственного ребёнка нет");

    std::ostringstream printed;
    fs.print(printed);
    std::string tree = printed.str();
    check(tree.find("docs/") != std::string::npos, "в дереве есть каталог docs");
    check(tree.find("main.txt (3)") != std::string::npos, "в дереве есть файл и его размер");
    check(tree.find("readme.txt (5)") != std::string::npos, "в дереве есть второй файл");

    check_throws([&] { fs.create_file(Path("docs") / "readme.txt", "other"); }, "два элемента с одним именем");
    check_throws([&] { fs.create_directory(Path("docs")); }, "каталог с занятым именем");
    check_throws([&] { fs.create_file(Path("missing") / "a.txt", "a"); }, "родитель не существует");
    check_throws([&] { fs.create_file(Path("notes.txt") / "inner.txt", "a"); }, "родитель — файл, не каталог");
    check_throws([&] { fs.create_file(Path(), "no"); }, "нельзя создать файл вместо корня");
    check_throws([&] { fs.create_directory(Path()); }, "нельзя создать каталог вместо корня");
    check_throws([&] { fs.remove(Path()); }, "нельзя удалить корень");
    check_throws([&] { fs.move(Path(), Path("docs")); }, "нельзя переместить корень");
    check_throws([&] { fs.size_of(Path("no") / "such"); }, "размер отсутствующего элемента");

    check_throws([&] { fs.move(Path("docs"), Path("docs") / "lab"); }, "нельзя переместить каталог в своего потомка");
    check_throws([&] { fs.move(Path("docs"), Path("docs")); }, "нельзя переместить каталог в самого себя");
    check_throws([&] { fs.move(Path("docs") / "readme.txt", Path("docs")); }, "имя в целевом каталоге уже занято");
    check(fs.find(Path("docs") / "readme.txt") != nullptr, "после отказа файл остался на месте");
    check(fs.find(Path("docs") / "lab") != nullptr, "после отказа каталог остался на месте");

    fs.move(Path("docs") / "readme.txt", Path("docs") / "lab");
    check(fs.find(Path("docs") / "readme.txt") == nullptr, "после переноса старый путь пуст");
    check(fs.find(Path("docs") / "lab" / "readme.txt") != nullptr, "после переноса новый путь есть");
    check(fs.size_of(Path("docs")) == 8, "размер после переноса тот же");
    check(fs.size_of(Path("docs") / "lab") == 8, "файлы переехали вместе с размером");

    fs.move(Path("notes.txt"), Path("docs"));
    check(fs.find(Path("notes.txt")) == nullptr, "файл ушёл из корня");
    check(fs.find(Path("docs") / "notes.txt") != nullptr, "файл пришёл в docs");

    fs.remove(Path("docs") / "lab" / "main.txt");
    check(fs.find(Path("docs") / "lab" / "main.txt") == nullptr, "файл удалён");
    check(fs.size_of(Path("docs") / "lab") == 5, "размер каталога уменьшился");

    fs.remove(Path("docs"));
    check(fs.find(Path("docs")) == nullptr, "каталог удалён вместе с содержимым");
    check(fs.size_of(Path()) == 0, "после удаления поддерева корень пуст");
    check_throws([&] { fs.remove(Path("docs")); }, "повторное удаление");
}

void test_tree() {
    std::cout << "\nДерево<int>\n";

    Tree<int> tree(1);
    Tree<int>::Node* two = tree.add_child(tree.root(), 2);
    Tree<int>::Node* three = tree.add_child(tree.root(), 3);
    Tree<int>::Node* four = tree.add_child(two, 4);

    check(tree.root()->value() == 1, "значение корня");
    check(tree.root()->parent() == nullptr, "у корня нет родителя");
    check(two->parent() == tree.root(), "у узла ровно один родитель");
    check(tree.children(tree.root()).size() == 2, "непосредственные дети");
    check(tree.descendants(tree.root()).size() == 3, "все потомки корня");
    check(tree.descendants(four).empty(), "у листа нет потомков");
    check(tree.descendants(two).size() == 1, "потомок не включает сам узел");

    std::vector<Tree<int>::Node*> path = tree.path_from_root(four);
    check(path.size() == 3 && path[0]->value() == 1 && path[1]->value() == 2 && path[2]->value() == 4,
          "путь от корня до листа");
    check(tree.path_from_root(tree.root()).size() == 1, "путь корня — это сам корень");

    check(tree.common_ancestor(four, three)->value() == 1, "общий предок разных веток");
    check(tree.common_ancestor(four, two)->value() == 2, "общий предок узла и его потомка");
    check(tree.common_ancestor(four, four)->value() == 4, "общий предок узла с самим собой");
    check(tree.common_ancestor(tree.root(), four)->value() == 1, "общий предок с корнем — корень");

    check_throws([&] { tree.remove_leaf(two); }, "нельзя удалить узел с потомком");
    check(two->child_count() == 1, "после отказа ребёнок на месте");
    check_throws([&] { tree.remove_leaf(tree.root()); }, "нельзя удалить корень");

    tree.remove_leaf(four);
    check(two->child_count() == 0, "лист удалён");
    check(tree.descendants(tree.root()).size() == 2, "потомок исчез из дерева");
    tree.remove_leaf(two);
    check(tree.children(tree.root()).size() == 1, "после удаления листа родителя тоже можно удалить");

    Tree<int> other(10);
    check_throws([&] { other.add_child(three, 5); }, "нельзя прицепить узел чужого дерева");
    check(tree.children(tree.root()).size() == 1, "чужое дерево не забрало узел");
    check_throws([&] { tree.add_child(nullptr, 6); }, "нельзя добавить к пустому родителю");
}

void test_history() {
    std::cout << "\nИстория версий\n";

    VersionHistory history(1, "Черновик");
    history.add_version(1, 2, "Вступление");
    history.add_version(1, 3, "Заключение");
    history.add_version(2, 4, "Правка вступления");
    history.add_version(3, 5, "Список литературы");

    check(history.version(4).title == "Правка вступления", "поиск версии по id");
    check(same_ids(history.children(1), {2, 3}), "непосредственные версии от корня");
    check(same_ids(history.children(4), {}), "у листа нет производных версий");
    check(same_ids(history.descendants(1), {2, 4, 3, 5}), "все версии, выросшие из корня");
    check(same_ids(history.descendants(2), {4}), "потомки одной ветки");
    check(same_ids(history.path(4), {1, 2, 4}), "путь от начальной версии");
    check(same_ids(history.path(1), {1}), "путь начальной версии");
    check(history.common_ancestor(4, 5).id == 1, "общий предок двух веток");
    check(history.common_ancestor(4, 2).id == 2, "общий предок версии и её основы");
    check(history.common_ancestor(5, 3).id == 3, "общий предок соседней пары");
    check(history.common_ancestor(2, 2).id == 2, "общий предок версии с собой");

    std::ostringstream printed;
    history.print(printed);
    std::string text = printed.str();
    check(text.find("1: Черновик") != std::string::npos, "печать корня");
    check(text.find("4: Правка вступления") != std::string::npos, "печать вложенной версии");
    check(text.find("\n  2: ") != std::string::npos, "дети напечатаны с отступом");

    check_throws([&] { history.add_version(1, 2, "ещё раз"); }, "id версии уникален");
    check(history.children(1).size() == 2, "повторный id не добавил ребёнка");
    check_throws([&] { history.add_version(99, 6, "мимо"); }, "нельзя ответвиться от отсутствующей версии");
    check_throws([&] { history.version(99); }, "отсутствующая версия");
    check_throws([&] { history.remove_version(2); }, "нельзя удалить версию с продолжением");
    check(history.version(4).id == 4, "после отказа версия-потомок жива");
    check_throws([&] { history.remove_version(1); }, "нельзя удалить начальную версию");
    check_throws([&] { history.remove_version(50); }, "нельзя удалить отсутствующую версию");

    history.remove_version(4);
    check_throws([&] { history.version(4); }, "лист удалён");
    check(history.descendants(2).empty(), "у родителя не осталось потомков");
    history.remove_version(2);
    check(same_ids(history.children(1), {3}), "ветка без потомков удалена");
    check(history.common_ancestor(3, 5).id == 3, "вторая ветка не пострадала");
}

void run_tests() {
    g_failed = 0;
    std::cout << "=== Тесты ===\n";
    test_path();
    test_filesystem();
    test_tree();
    test_history();
    std::cout << "\nПровалено: " << g_failed << "\n";
}

void demo_files() {
    std::cout << "\n=== Задание 1. Файлы и каталоги ===\n";
    FileSystem fs;
    fs.create_directory(Path("home"));
    fs.create_directory(Path("home") / "docs");
    fs.create_file(Path("home") / "docs" / "report.txt", "otchet");
    fs.create_file(Path("home") / "readme.txt", "hello");

    std::cout << "Сразу после создания:\n";
    fs.print(std::cout);
    std::cout << "Размер home = " << fs.size_of(Path("home")) << "\n";
    std::cout << fs.find(Path("home") / "docs" / "report.txt")->describe() << "\n";

    std::cout << "\nПеренос readme.txt в docs:\n";
    fs.move(Path("home") / "readme.txt", Path("home") / "docs");
    fs.print(std::cout);

    std::cout << "\nПеренос docs внутрь себя:\n";
    try {
        fs.move(Path("home") / "docs", Path("home") / "docs");
        std::cout << "ошибка: перенос прошёл\n";
    } catch (const std::exception& ex) {
        std::cout << ex.what() << "\n";
    }
    std::cout << "Дерево не изменилось:\n";
    fs.print(std::cout);
}

void demo_history() {
    std::cout << "\n=== Задание 2. История версий ===\n";
    VersionHistory history(1, "Черновик");
    history.add_version(1, 2, "Вступление");
    history.add_version(2, 4, "Правка вступления");
    history.add_version(1, 3, "Заключение");
    history.add_version(3, 5, "Список литературы");

    history.print(std::cout);
    std::cout << "Путь до 4:";
    std::vector<VersionData> to_four = history.path(4);
    for (std::size_t i = 0; i < to_four.size(); ++i) {
        std::cout << " " << to_four[i].id;
    }
    std::cout << "\n";
    std::cout << "Общий предок 4 и 5: " << history.common_ancestor(4, 5).id << "\n";
    std::cout << "Общий предок 4 и 2: " << history.common_ancestor(4, 2).id << "\n";

    std::cout << "Удаление версии 2, у неё есть продолжение:\n";
    try {
        history.remove_version(2);
        std::cout << "ошибка: удаление прошло\n";
    } catch (const std::exception& ex) {
        std::cout << ex.what() << "\n";
    }
    std::cout << "Удаление листа 4, затем версии 2:\n";
    history.remove_version(4);
    history.remove_version(2);
    history.print(std::cout);
}

}  

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    std::cout << "Меню\n";
    std::cout << "1 - демо: файлы и каталоги\n";
    std::cout << "2 - демо: история версий\n";
    std::cout << "3 - тесты\n";
    std::cout << "0 - выход\n";

    run_tests();

    while (true) {
        std::cout << "\n> ";
        int command = -1;
        if (!(std::cin >> command)) {
            break;
        }
        if (command == 0) {
            break;
        }
        if (command == 1) {
            demo_files();
        } else if (command == 2) {
            demo_history();
        } else if (command == 3) {
            run_tests();
        } else {
            std::cout << "нет такой команды\n";
        }
    }

    return g_failed == 0 ? 0 : 1;
}
