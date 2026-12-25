#pragma once

#include <atomic>
#include <concepts>
#include <cstddef>
#include <exception>
#include <optional>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include <beman/execution/execution.hpp>

// The check wants template parameter packs in CamelCase, but applies that to function parameter packs as well.
// NOLINTBEGIN(readability-identifier-naming)
namespace koyu {
    namespace execution = beman::execution;

    namespace detail {
        // What the children of a `when_any` see: its own stop token, and the forwarding queries of the receiver's environment.
        template<typename Env>
        struct when_any_env {
            [[nodiscard]] auto query(execution::get_stop_token_t /*query*/) const noexcept -> execution::inplace_stop_token {
                return stop;
            }

            template<typename Query>
                requires(execution::forwarding_query(Query{}) && requires(const Env& env, Query query) { env.query(query); })
            [[nodiscard]] auto query(Query query) const noexcept {
                return base.query(query);
            }

            execution::inplace_stop_token stop;
            Env base;
        };

        // The union of several `completion_signatures`, with decayed arguments since `when_any` stores the results.
        template<typename Merged, typename... Pending>
        struct merge_signatures {
            using type = Merged;
        };

        template<typename Merged, typename... Pending>
        struct merge_signatures<Merged, execution::completion_signatures<>, Pending...> : merge_signatures<Merged, Pending...> {};

        template<typename... Merged, typename Tag, typename... Args, typename... Rest, typename... Pending>
        struct merge_signatures<execution::completion_signatures<Merged...>,
                                execution::completion_signatures<Tag(Args...), Rest...>,
                                Pending...>
            : merge_signatures<std::conditional_t<(std::same_as<Merged, Tag(std::decay_t<Args>...)> || ...),
                                                  execution::completion_signatures<Merged...>,
                                                  execution::completion_signatures<Merged..., Tag(std::decay_t<Args>...)>>,
                               execution::completion_signatures<Rest...>,
                               Pending...> {};

        template<typename... Args>
        inline constexpr bool nothrow_storable_v = (std::is_nothrow_constructible_v<std::decay_t<Args>, Args> && ...);

        template<typename Signature>
        struct is_nothrow_storable;

        template<typename Tag, typename... Args>
        struct is_nothrow_storable<Tag(Args...)> : std::bool_constant<nothrow_storable_v<Args...>> {};

        // Storing a result that may throw adds an error completion.
        template<typename Signatures>
        struct storage_error_signatures;

        template<typename... Signatures>
        struct storage_error_signatures<execution::completion_signatures<Signatures...>> {
            using type = std::conditional_t<(is_nothrow_storable<Signatures>::value && ...),
                                            execution::completion_signatures<>,
                                            execution::completion_signatures<execution::set_error_t(std::exception_ptr)>>;
        };

        template<typename Env, typename... Senders>
        using when_any_signatures_t = merge_signatures<
            execution::completion_signatures<>,
            execution::completion_signatures_of_t<Senders, when_any_env<Env>>...,
            typename storage_error_signatures<execution::completion_signatures_of_t<Senders, when_any_env<Env>>>::type...>::type;

        template<typename Signature>
        struct outcome_of;

        template<typename Tag, typename... Args>
        struct outcome_of<Tag(Args...)> {
            using type = std::tuple<Tag, Args...>;
        };

        template<typename Receiver, typename Signatures>
        class when_any_state;

        template<typename Receiver, typename... Signatures>
        class when_any_state<Receiver, execution::completion_signatures<Signatures...>> {
        private:
            struct forward_stop {
                auto operator()() const noexcept -> void {
                    self->on_stop();
                }

                when_any_state* self = nullptr;
            };

            using stop_token_t = execution::stop_token_of_t<execution::env_of_t<Receiver>>;

        public:
            when_any_state(std::size_t children, Receiver receiver) noexcept :
                receiver_(std::move(receiver)), pending_(children) {
            }

            when_any_state(const when_any_state&) = delete;

            when_any_state(when_any_state&&) = delete;

        public:
            ~when_any_state() noexcept = default;

        public:
            auto operator=(const when_any_state&) -> when_any_state& = delete;

            auto operator=(when_any_state&&) -> when_any_state& = delete;

        public:
            [[nodiscard]] auto get_child_env() const noexcept -> when_any_env<execution::env_of_t<Receiver>> {
                return {.stop = stop_source_.get_token(), .base = execution::get_env(receiver_)};
            }

            // Has to be called before any child is started.
            auto forward_stop_requests() noexcept -> void {
                const auto stop = execution::get_stop_token(execution::get_env(receiver_));
                on_stop_.emplace(stop, forward_stop{.self = this});
                // `inplace_stop_callback` can miss a request made while it is being registered.
                if (stop.stop_requested()) {
                    (void)stop_source_.request_stop();
                }
            }

            // Called once by each child. The first call decides the outcome, the last one completes the operation.
            template<typename Tag, typename... Args>
            auto complete_child(Tag tag, Args&&... args) noexcept -> void {
                if (!decided_.exchange(true, std::memory_order_acq_rel)) {
                    store(tag, std::forward<Args>(args)...);
                    // Children may complete within this call, but not the operation: this child has not arrived yet.
                    (void)stop_source_.request_stop();
                }
                arrive();
            }

        private:
            template<typename Tag, typename... Args>
            auto store(Tag tag, Args&&... args) noexcept -> void {
                using outcome_t = std::tuple<Tag, std::decay_t<Args>...>;
                if constexpr (nothrow_storable_v<Args...>) {
                    outcome_.template emplace<outcome_t>(tag, std::forward<Args>(args)...);
                }
                else {
                    try {
                        outcome_.template emplace<outcome_t>(tag, std::forward<Args>(args)...);
                    }
                    catch (...) {
                        outcome_.template emplace<std::tuple<execution::set_error_t, std::exception_ptr>>(
                            execution::set_error, std::current_exception());
                    }
                }
            }

            // Completing could destroy the caller's stop source, which is running this. So it is left to the last child, whose
            // thread waits in `complete()` for this to return, unless that child completes on this very thread.
            auto on_stop() noexcept -> void {
                stopping_thread_.store(std::this_thread::get_id(), std::memory_order_relaxed);
                (void)stop_source_.request_stop();
                stopping_thread_.store(std::thread::id{}, std::memory_order_relaxed);
                if (completion_deferred_) {
                    complete();
                }
            }

            auto arrive() noexcept -> void {
                if (pending_.fetch_sub(1, std::memory_order_acq_rel) != 1) {
                    return;
                }
                if (stopping_thread_.load(std::memory_order_relaxed) == std::this_thread::get_id()) {
                    // Within `on_stop()`, which is still using `stop_source_`.
                    completion_deferred_ = true;
                    return;
                }
                complete();
            }

            auto complete() noexcept -> void {
                // Waits for a concurrent `on_stop()`.
                on_stop_.reset();
                std::visit(
                    [this]<typename Outcome>(Outcome& outcome) noexcept {
                        if constexpr (!std::same_as<Outcome, std::monostate>) {
                            std::apply(
                                [this](auto tag, auto&... results) noexcept { tag(std::move(receiver_), std::move(results)...); },
                                outcome);
                        }
                    },
                    outcome_);
            }

        private:
            Receiver receiver_;
            // The children that have not completed yet.
            std::atomic<std::size_t> pending_;
            std::atomic<bool> decided_{false};
            std::atomic<std::thread::id> stopping_thread_;
            // Only used by the thread running `on_stop()`.
            bool completion_deferred_ = false;
            std::variant<std::monostate, typename outcome_of<Signatures>::type...> outcome_;
            execution::inplace_stop_source stop_source_;
            std::optional<execution::stop_callback_for_t<stop_token_t, forward_stop>> on_stop_;
        };

        template<typename State>
        struct when_any_receiver {
            using receiver_concept = execution::receiver_tag;

            [[nodiscard]] auto get_env() const noexcept {
                return state->get_child_env();
            }

            template<typename... Args>
            auto set_value(Args&&... args) && noexcept -> void {
                state->complete_child(execution::set_value, std::forward<Args>(args)...);
            }

            template<typename Error>
            auto set_error(Error&& error) && noexcept -> void {
                state->complete_child(execution::set_error, std::forward<Error>(error));
            }

            auto set_stopped() && noexcept -> void {
                state->complete_child(execution::set_stopped);
            }

            State* state = nullptr;
        };

        // `Index` keeps the bases of `when_any_operation` distinct.
        template<std::size_t Index, typename Sender, typename Receiver>
        struct when_any_child {
            when_any_child(Sender&& sender, Receiver receiver) :
                operation(execution::connect(std::move(sender), std::move(receiver))) {
            }

            execution::connect_result_t<Sender, Receiver> operation;
        };

        template<typename Indices, typename State, typename... Senders>
        class when_any_operation;

        template<std::size_t... Index, typename State, typename... Senders>
        class when_any_operation<std::index_sequence<Index...>, State, Senders...>
            : State, when_any_child<Index, Senders, when_any_receiver<State>>... {
        public:
            using operation_state_concept = execution::operation_state_tag;

        public:
            template<typename Receiver>
            when_any_operation(Receiver&& receiver, std::tuple<Senders...>& senders) :
                State(sizeof...(Senders), std::forward<Receiver>(receiver)),
                when_any_child<Index, Senders, when_any_receiver<State>>(std::move(std::get<Index>(senders)),
                                                                         when_any_receiver<State>{.state = this})... {
            }

        public:
            auto start() & noexcept -> void {
                this->forward_stop_requests();
                (execution::start(static_cast<when_any_child<Index, Senders, when_any_receiver<State>>&>(*this).operation), ...);
            }
        };

        template<typename... Senders>
        class when_any_sender {
        public:
            using sender_concept = execution::sender_tag;

        public:
            explicit when_any_sender(std::tuple<Senders...> senders) : senders_(std::move(senders)) {
            }

        public:
            template<typename, typename Env = execution::env<>>
                requires(execution::sender_in<Senders, when_any_env<Env>> && ...)
            static consteval auto get_completion_signatures() noexcept -> when_any_signatures_t<Env, Senders...> {
                return {};
            }

            template<execution::receiver Receiver>
            [[nodiscard]] auto connect(Receiver receiver) && {
                using state_t = when_any_state<Receiver, when_any_signatures_t<execution::env_of_t<Receiver>, Senders...>>;
                return when_any_operation<std::index_sequence_for<Senders...>, state_t, Senders...>(std::move(receiver),
                                                                                                    senders_);
            }

        private:
            std::tuple<Senders...> senders_;
        };
    } // namespace detail

    // Starts all `senders` and completes like the first of them to complete, whether with a value, an error or `set_stopped()`.
    // The others are then requested to stop, and their results dropped; `when_any` completes once all of them have, on the
    // thread of the last one. A stop request from the caller is passed on to all of them.
    // Senders with different value types can be awaited through `execution::into_variant`.
    template<execution::sender... Senders>
        requires(sizeof...(Senders) > 0)
    [[nodiscard]] auto when_any(Senders&&... senders) -> detail::when_any_sender<std::remove_cvref_t<Senders>...> {
        return detail::when_any_sender<std::remove_cvref_t<Senders>...>({std::forward<Senders>(senders)...});
    }
} // namespace koyu

// NOLINTEND(readability-identifier-naming)
