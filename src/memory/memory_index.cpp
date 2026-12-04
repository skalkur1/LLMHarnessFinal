// src/memory/memory_index.cpp. Spec §4.3.

#include "memory/memory_index.h"

MemoryIndex::~MemoryIndex() {
    clear();
}

bool MemoryIndex::insert(MemoryRecord rec) {
    if (find(rec.id) != nullptr) { // uses zybooks bstinsertkey, duplicate keys not allowed
        return false;
    }
    Node* newNode = new Node; // this creates the new node that holds the record
    newNode->rec = rec;
    if (root_ == nullptr) { // same as zybooks bstinsertnode
        root_ = newNode;
    }
    else {
        Node* currentNode = root_;
        while (currentNode != nullptr) {
            if (newNode->rec.id < currentNode->rec.id) {
                
                if (currentNode->left == nullptr) {
                    currentNode->left = newNode;
                    currentNode = nullptr;
                }

                else {
                    currentNode = currentNode->left;
                }
            }
            else {
                if (currentNode->right == nullptr) {
                    currentNode->right = newNode;
                    currentNode = nullptr;
                }
                else {
                    currentNode = currentNode->right;
                }
            }
        }
    }
    count_++;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    Node* currentNode = root_; // uses zybooks bstsearch
    while (currentNode != nullptr) {
        if (currentNode->rec.id == id) {
            return &currentNode->rec;
        }
        else if (id < currentNode->rec.id) {
            currentNode = currentNode->left;
        }
        else {
            currentNode = currentNode->right;
        }
    }
    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    Node* parent = nullptr; // uses zybooks bstremove

    Node* currentNode = root_;
    while (currentNode != nullptr) {
        if (currentNode->rec.id == id) {
            if (currentNode->left == nullptr && currentNode->right == nullptr) {
                if (parent == nullptr) {
                    root_ = nullptr;
                }
                else if (parent->left == currentNode) {
                    parent->left = nullptr;
                }
                else {
                    parent->right = nullptr;
                }

                delete currentNode;
                count_--;
                return true;
            }

            else if (currentNode->right == nullptr) {
                if (parent == nullptr) {
                    root_ = currentNode->left;
                }
                else if (parent->left == currentNode) {
                    parent->left = currentNode->left;
                }

                else {
                    parent->right = currentNode->left;
                }
                delete currentNode;
                count_--;
                return true;
            }


            else if (currentNode->left == nullptr) {
                if (parent == nullptr) {
                    root_ = currentNode->right;
                }
                else if (parent->left == currentNode) {
                    parent->left = currentNode->right;
                }
                else {
                    parent->right = currentNode->right;
                }
                delete currentNode;
                count_--;
                return true;
            }
            else {
                Node* successor = currentNode->right;
                while (successor->left != nullptr) {
                    successor = successor->left;
                }
                currentNode->rec = successor->rec; // this copies the successor up so the loop can remove the old copy
                parent = currentNode;
                currentNode = currentNode->right;
                id = successor->rec.id;
            }
        }
        else if (currentNode->rec.id < id) {
            parent = currentNode;
            currentNode = currentNode->right;
        }
        else {
            parent = currentNode;
            currentNode = currentNode->left;
        }
    }
    return false;

}

std::size_t MemoryIndex::size() const noexcept { return count_; }

std::size_t MemoryIndex::height() const {
    return heightOf(root_);
}

std::size_t MemoryIndex::heightOf(const Node* node) {
    if (node == nullptr) {
        return 0;
    }
    std::size_t leftHeight = heightOf(node->left);
    std::size_t rightHeight = heightOf(node->right);

    if (leftHeight > rightHeight) { // this picks the taller side and adds one for this node
        return leftHeight + 1;
    }
    else {
        return rightHeight + 1;
    }
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
    inOrder(root_, fn);
}
void MemoryIndex::inOrder(const Node* node, const std::function<void(const MemoryRecord&)>& visitorFunction) {
    if (node == nullptr) {
        return;

    }
    inOrder(node->left, visitorFunction);

    visitorFunction(node->rec);
    inOrder(node->right, visitorFunction);
}
void MemoryIndex::clear() {

    destroyTree(root_);
    root_ = nullptr; // this stops the destructor from freeing the nodes a second time
    count_ = 0;
}
void MemoryIndex::destroyTree(Node* node) {
    if (node != nullptr) {
        destroyTree(node->left);
        destroyTree(node->right);
        delete node;

    }
}
