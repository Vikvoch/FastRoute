// Minimal multicast event (replacement for C# `event EventHandler<T>`), for non-QObject core classes.
#pragma once

#include <functional>
#include <utility>
#include <vector>

namespace fr {

template <typename... Args>
class Event {
public:
    using Handler = std::function<void(Args...)>;
    using Token = size_t;

    Token connect(Handler h) {
        handlers_.emplace_back(++next_, std::move(h));
        return next_;
    }
    void disconnect(Token t) {
        std::erase_if(handlers_, [t](const auto& p) { return p.first == t; });
    }
    void clear() { handlers_.clear(); }
    bool empty() const { return handlers_.empty(); }
    void operator()(Args... args) const {
        const auto copy = handlers_;  // handlers may disconnect while being invoked
        for (const auto& [token, h] : copy) h(args...);
    }

private:
    std::vector<std::pair<Token, Handler>> handlers_;
    Token next_ = 0;
};

}  // namespace fr
