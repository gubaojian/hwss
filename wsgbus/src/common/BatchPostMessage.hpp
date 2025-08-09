#ifndef BatchPostMessage_hpp
#define BatchPostMessage_hpp

#include <vector>
#include <memory>
#include <iostream>


template <typename T>
using OnBatchMessageAction = std::function<void(std::shared_ptr<std::vector<T>>&)>;



template <typename T>
class BatchPostMessage {
    public :
    explicit BatchPostMessage(size_t size)
     : batchSize(size)
     , messages(std::make_shared<std::vector<T>>())
    {
        messages->reserve(size);
    };
    
public:
    void add(const T& t) {
        messages->push_back(t);
        flushIfOverBatchSize();
    }
    
    void flush() {
        if (!messages->empty()) {
            std::shared_ptr<std::vector<T>> batchMessages;
            {
               batchMessages = messages;
               messages = std::make_shared<std::vector<T>>();
            }
            if (_onBatchMessage != nullptr) {
                _onBatchMessage(batchMessages);
            }
        }
    }
    
    void setOnBatchMessageAction(OnBatchMessageAction<T> action) {
        _onBatchMessage = action;
    }
    
private:
    void flushIfOverBatchSize() {
        if (messages->size() >= batchSize) {
            flush();
        }
    }
    
private:
    size_t batchSize;
    OnBatchMessageAction<T> _onBatchMessage = nullptr;
    std::shared_ptr<std::vector<T>> messages;
};

#endif /* BatchPost_hpp */
