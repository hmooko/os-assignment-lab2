/*
*  DKU Operating System Lab (2026)
*      Lab2 (Concurrency Data Structure: Hash Table)
*      Student id : 32220222
*      Student name : 구현모
*      Date: 2026-05-17
*/


#include "hashtable_impl.h"
#include <cstdlib>
#include <vector>
#include <algorithm>

namespace {

// 잠금 정책과 관계없이 하나의 버킷 체인에 key/value를 삽입한다.
void insert_into_bucket(HTNode** bucket, int key, int value) {
    // 같은 key가 이미 있으면 value와 update count만 갱신한다.
    for (HTNode* node = *bucket; node != nullptr; node = node->next) {
        if (node->key == key) {
            node->value += value;
            node->upd_cnt += 1;
            return;
        }
    }

    // 같은 key가 없으면 새 노드를 체인의 맨 앞에 연결한다.
    HTNode* new_node = new HTNode;
    new_node->key = key;
    new_node->value = value;
    new_node->upd_cnt = 0;
    new_node->next = *bucket;
    *bucket = new_node;
}

// 하나의 버킷 체인에서 key를 찾아 value를 반환한다.
int lookup_from_bucket(HTNode* bucket, int key) {
    // 체인을 순회하며 일치하는 key를 찾는다.
    for (HTNode* node = bucket; node != nullptr; node = node->next) {
        if (node->key == key) {
            return node->value;
        }
    }

    // key가 존재하지 않으면 과제 요구사항에 따라 0을 반환한다.
    return 0;
}

// 하나의 버킷 체인에서 key에 해당하는 노드를 제거한다.
void remove_from_bucket(HTNode** bucket, int key) {
    HTNode* prev = nullptr;
    HTNode* cur = *bucket;

    // 이전 노드를 기억하면서 삭제 대상 key를 찾는다.
    while (cur != nullptr) {
        if (cur->key == key) {
            if (prev == nullptr) {
                *bucket = cur->next;
            } else {
                prev->next = cur->next;
            }
            delete cur;
            return;
        }

        prev = cur;
        cur = cur->next;
    }
}

}

// DefaultHashTable
// DefaultHashTable 생성자
DefaultHashTable::DefaultHashTable(int num_buckets) : num_buckets_(num_buckets) {
    // 버킷 배열 할당 및 초기화 (모두 nullptr)
    buckets_ = new HTNode*[num_buckets_];
    for (int i = 0; i < num_buckets_; i++) {
        buckets_[i] = nullptr;
    }
}

// DefaultHashTable 소멸자
DefaultHashTable::~DefaultHashTable() {
    // 각 버킷의 체인 노드 전부 해제
    for (int i = 0; i < num_buckets_; i++) {
        HTNode* node = buckets_[i];
        while (node) {
            HTNode* tmp = node->next;
            delete node;
            node = tmp;
        }
    }
    delete[] buckets_;
}

// 해시 함수 : key를 버킷 수로 나눈 나머지
int DefaultHashTable::hash_func(int key) {
    return key % num_buckets_;
}

// 순회 함수 : 전체 버킷을 순회하여 key 오름차순으로 정렬 후 arr에 저장
// Hash Table은 삽입 순서를 보장하지 않으므로, std::sort로 정렬한다.
void DefaultHashTable::traversal(KVC* arr) {
    std::vector<KVC> tmp;
    for (int i = 0; i < num_buckets_; i++) {
        HTNode* node = buckets_[i];
        while (node) {
            KVC kvc;
            kvc.key     = node->key;
            kvc.value   = node->value;
            kvc.upd_cnt = node->upd_cnt;
            tmp.push_back(kvc);
            node = node->next;
        }
    }
    // key 기준 오름차순 정렬 (std::map 순회와 동일한 순서 보장)
    std::sort(tmp.begin(), tmp.end(), [](const KVC& a, const KVC& b) {
        return a.key < b.key;
    });
    for (int i = 0; i < (int)tmp.size(); i++) {
        arr[i] = tmp[i];
    }
}

// HashTable (without lock)
// HashTable 생성자
HashTable::HashTable(int num_buckets) : DefaultHashTable(num_buckets) {}

// HashTable 소멸자
HashTable::~HashTable() {}

void HashTable::insert(int key, int value) {
    // lock이 없는 버전이므로 해당 버킷 체인에 바로 삽입한다.
    int bucket_idx = hash_func(key);
    insert_into_bucket(&buckets_[bucket_idx], key, value);
}

int HashTable::lookup(int key) {
    // lock이 없는 버전이므로 해당 버킷 체인을 바로 조회한다.
    int bucket_idx = hash_func(key);
    return lookup_from_bucket(buckets_[bucket_idx], key);
}

void HashTable::remove(int key) {
    // lock이 없는 버전이므로 해당 버킷 체인에서 바로 삭제한다.
    int bucket_idx = hash_func(key);
    remove_from_bucket(&buckets_[bucket_idx], key);
}

void HashTable::traversal(KVC* arr) {
    // 단일 스레드 검증 시에는 부모 클래스의 정렬 순회 로직을 그대로 사용한다.
    DefaultHashTable::traversal(arr);
}

// CoarseHashTable (coarse-grained lock)
// CoarseHashTable 생성자
CoarseHashTable::CoarseHashTable(int num_buckets) : DefaultHashTable(num_buckets) {
    pthread_mutex_init(&mutex_lock, nullptr);
}

// CoarseHashTable 소멸자
CoarseHashTable::~CoarseHashTable() {
    pthread_mutex_destroy(&mutex_lock);
}

void CoarseHashTable::insert(int key, int value) {
    // 테이블 전체를 하나의 critical section으로 보호한다.
    pthread_mutex_lock(&mutex_lock);
    int bucket_idx = hash_func(key);
    insert_into_bucket(&buckets_[bucket_idx], key, value);
    pthread_mutex_unlock(&mutex_lock);
}

int CoarseHashTable::lookup(int key) {
    // 조회 중 다른 스레드의 삽입/삭제가 끼어들지 못하게 전체 lock을 잡는다.
    pthread_mutex_lock(&mutex_lock);
    int bucket_idx = hash_func(key);
    int value = lookup_from_bucket(buckets_[bucket_idx], key);
    pthread_mutex_unlock(&mutex_lock);
    return value;
}

void CoarseHashTable::remove(int key) {
    // 삭제는 링크 변경과 메모리 해제를 포함하므로 전체 lock으로 보호한다.
    pthread_mutex_lock(&mutex_lock);
    int bucket_idx = hash_func(key);
    remove_from_bucket(&buckets_[bucket_idx], key);
    pthread_mutex_unlock(&mutex_lock);
}

void CoarseHashTable::traversal(KVC* arr) {
    // 순회 중 테이블 상태가 변하지 않도록 전체 lock을 잡고 정렬 순회한다.
    pthread_mutex_lock(&mutex_lock);
    DefaultHashTable::traversal(arr);
    pthread_mutex_unlock(&mutex_lock);
}

// FineHashTable (fine-grained lock)
// FineHashTable 생성자
FineHashTable::FineHashTable(int num_buckets) : DefaultHashTable(num_buckets) {
    // 버킷 수만큼 뮤텍스 배열 할당 및 초기화
    bucket_locks = new pthread_mutex_t[num_buckets_];
    for (int i = 0; i < num_buckets_; i++) {
        pthread_mutex_init(&bucket_locks[i], nullptr);
    }
}

// FineHashTable 소멸자
FineHashTable::~FineHashTable() {
    for (int i = 0; i < num_buckets_; i++) {
        pthread_mutex_destroy(&bucket_locks[i]);
    }
    delete[] bucket_locks;
}

void FineHashTable::insert(int key, int value) {
    // key가 속한 버킷만 잠가 서로 다른 버킷 작업은 병렬 수행되게 한다.
    int bucket_idx = hash_func(key);
    pthread_mutex_lock(&bucket_locks[bucket_idx]);
    insert_into_bucket(&buckets_[bucket_idx], key, value);
    pthread_mutex_unlock(&bucket_locks[bucket_idx]);
}

int FineHashTable::lookup(int key) {
    // 조회 대상 버킷만 보호하여 불필요한 전체 lock 경합을 줄인다.
    int bucket_idx = hash_func(key);
    pthread_mutex_lock(&bucket_locks[bucket_idx]);
    int value = lookup_from_bucket(buckets_[bucket_idx], key);
    pthread_mutex_unlock(&bucket_locks[bucket_idx]);
    return value;
}

void FineHashTable::remove(int key) {
    // 삭제 대상 버킷만 잠그고 체인의 링크를 안전하게 수정한다.
    int bucket_idx = hash_func(key);
    pthread_mutex_lock(&bucket_locks[bucket_idx]);
    remove_from_bucket(&buckets_[bucket_idx], key);
    pthread_mutex_unlock(&bucket_locks[bucket_idx]);
}

void FineHashTable::traversal(KVC* arr) {
    // deadlock을 피하기 위해 항상 낮은 인덱스부터 모든 버킷 lock을 획득한다.
    for (int i = 0; i < num_buckets_; i++) {
        pthread_mutex_lock(&bucket_locks[i]);
    }

    DefaultHashTable::traversal(arr);

    // 획득 순서의 역순으로 lock을 해제한다.
    for (int i = num_buckets_ - 1; i >= 0; i--) {
        pthread_mutex_unlock(&bucket_locks[i]);
    }
}
