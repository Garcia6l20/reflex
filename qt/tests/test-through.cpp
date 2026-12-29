#include <doctest/doctest.h>

#include <reflex/const_check.hpp>
#include <reflex/qt.hpp>

#include <QtCore/QPauseAnimation>
#include <QtCore/QPointer>
#include <QtCore/QString>

#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

namespace qt  = reflex::qt;
namespace qtd = reflex::qt::detail;

namespace reaching
{
class store;

/** @brief declared before the class of its holder is complete */
struct buyer : qt::object<buyer>
{
  explicit buyer(store* from = nullptr) : from{from}
  {}

  [[= qt::prop{}]] store* from = nullptr;
  qt::follow<^^from>      from_link{this};
  [[= qt::prop{}]] int    price = 5;

  [[= qt::prop{}, = qt::depends<^^price, qt::through<^^from, "gold">>]] int left() const;

  void turn(store* to_from, int to_price)
  {
    change(from, to_from, price, to_price);
  }
};

struct vault : qt::object<vault>
{
  [[= qt::prop{}]] int                gold   = 10;
  [[= qt::prop{.notify = false}]] int quiet  = 0;
  [[= qt::prop{}]] const int          limit  = 9;
  [[= qt::prop{.name = "size"}]] int  m_size = 1;

  /** @brief how many connections there are to the signal of @ref gold */
  int heard_by() const
  {
    return receivers(SIGNAL(goldChanged(int)));
  }
};

class store : public qt::object<store, vault>
{
public:
  [[= qt::prop{}]] int low  = 1;
  [[= qt::prop{}]] int high = 2;

  [[= qt::notifier<^^low>, = qt::notifier<^^high>]] signal<> rangeChanged{this};

  void stretch(int to_low, int to_high)
  {
    change(low, to_low, high, to_high);
  }
};

int buyer::left() const
{
  return from == nullptr ? -1 : from->gold - price;
}

/** @brief every kind of holder, and what each hears */
template <typename Holder> struct holding : qt::object<holding<Holder>>
{
  explicit holding(Holder held) : holder{std::forward<Holder>(held)}
  {}

  Holder               holder;
  qt::follow<^^holder> link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^holder, "gold">>]] int seen() const
  {
    ++reads;
    return 1;
  }

  mutable int reads = 0;
};

/** @brief keeps a pointer to an object that may be dead, and never reads it */
struct holding_on : qt::object<holding_on>
{
  explicit holding_on(store* from) : from{from}
  {}

  [[= qt::prop{}]] store* from;
  qt::follow<^^from>      link{this};
  [[= qt::prop{}]] int    price = 5;

  [[= qt::prop{}, = qt::depends<^^price, qt::through<^^from, "gold">>]] int left() const
  {
    return price;
  }
};

struct owning : qt::object<owning>
{
  store                inside;
  qt::follow<^^inside> link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^inside, ^^vault::gold>>]] int twice() const
  {
    return 2 * inside.gold;
  }
};

struct watcher : qt::object<watcher>
{
  [[= qt::prop{}]] QPointer<store> from;
  qt::follow<^^from>               link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const
  {
    return from ? from->gold : -1;
  }
  [[= qt::prop{},
    = qt::depends<qt::through<^^from, "gold">, qt::through<^^from, "size">>]] int worth() const
  {
    return from ? from->gold * from->m_size : -1;
  }
  [[= qt::prop{}, = qt::depends<^^gold, ^^worth>]] int both() const
  {
    return gold() + worth();
  }
};

/** @brief two holders, which may have the same object */
struct pair : qt::object<pair>
{
  [[= qt::prop{}]] store* left  = nullptr;
  [[= qt::prop{}]] store* right = nullptr;
  qt::follow<^^left>      left_link{this};
  qt::follow<^^right>     right_link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^left, "gold">>]] int of_left() const
  {
    return left ? left->gold : -1;
  }
  [[= qt::prop{}, = qt::depends<qt::through<^^right, "gold">>]] int of_right() const
  {
    return right ? right->gold : -1;
  }
};

/** @brief assigns the holder in the body of its constructor, with an announcement or without */
struct late : qt::object<late>
{
  late(store& to, bool announced)
  {
    if(announced)
    {
      set(from, &to);
    }
    else
    {
      from = &to;
    }
  }

  [[= qt::prop{}]] store* from = nullptr;
  qt::follow<^^from>      link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const
  {
    return from ? from->gold : -1;
  }
};

/** @brief a holder in the base, silent, and one property more to hear of there */
struct base : qt::object<base>
{
  [[= qt::prop{.notify = false}]] store* from = nullptr;
};

struct derived : qt::object<derived, base>
{
  qt::follow<^^base::from> link{this};

  [[= qt::prop{}]] int own = 0;

  [[= qt::prop{}, = qt::depends<qt::through<^^base::from, "gold">>]] int gold() const
  {
    return from ? from->gold : -1;
  }

  void turn(store* to_from, int to_own)
  {
    change(from, to_from, own, to_own);
  }
};

/** @brief depends on what a base computes from another object */
struct further : qt::object<further, derived>
{
  [[= qt::prop{}, = qt::depends<^^derived::gold>]] int more() const
  {
    return gold() + 1;
  }
};

/** @brief a base and a class above it, each following the one holder */
struct first_level : qt::object<first_level>
{
  [[= qt::prop{}]] store* from = nullptr;
  qt::follow<^^from>      first_link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int one() const
  {
    return from ? from->gold : -1;
  }
};

struct second_level : qt::object<second_level, first_level>
{
  qt::follow<^^first_level::from> second_link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^first_level::from, "gold">>]] int two() const
  {
    return from ? 2 * from->gold : -1;
  }
};

/** @brief a link in a chain: its value is one more than the next one has */
struct chained : qt::object<chained>
{
  [[= qt::prop{}]] chained* next = nullptr;
  qt::follow<^^next>        link{this};
  [[= qt::prop{}]] int      own = 0;

  [[= qt::prop{}, = qt::depends<^^own, qt::through<^^next, "total">>]] int total() const
  {
    return next ? next->total() + 1 : own;
  }
};

/** @brief one of two that follow each other, where only one gives the value */
struct mutual : qt::object<mutual>
{
  [[= qt::prop{}]] mutual* other = nullptr;
  qt::follow<^^other>      link{this};
  [[= qt::prop{}]] int     own   = 0;
  bool                     leads = false;

  [[= qt::prop{}, = qt::depends<^^own, qt::through<^^other, "level">>]] int level() const
  {
    return leads or other == nullptr ? own : other->level();
  }
  [[= qt::listener<^^level>]] void heard()
  {
    ++told;
  }

  int told = 0;
};

/** @brief two properties over the one of the other object */
struct twofold : qt::object<twofold>
{
  [[= qt::prop{}]] twofold* other = nullptr;
  qt::follow<^^other>       link{this};
  [[= qt::prop{}]] int      own   = 0;
  bool                      leads = false;

  [[= qt::prop{}, = qt::depends<^^own, qt::through<^^other, "level">>]] int level() const
  {
    return leads or other == nullptr ? own : other->level();
  }
  [[= qt::prop{}, = qt::depends<qt::through<^^other, "level">>]] int twice() const
  {
    return 2 * level();
  }
};

/** @brief a setter that tries another holder, tells something else, and takes the old one back */
struct doubting : qt::object<doubting>
{
  friend qt::access<doubting>;

  [[= qt::prop{}]] store* from = nullptr;
  qt::follow<^^from>      link{this};
  [[= qt::prop{}]] int    refused = 0;

  [[= qt::prop{}, = qt::depends<^^refused, qt::through<^^from, "gold">>]] int sum() const
  {
    return refused + (from ? from->gold : 0);
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^sum>]] bool odd() const
  {
    return sum() % 2 != 0;
  }

private:
  [[= qt::setter<^^from>]] void setFrom(store* to)
  {
    store* const before = from;
    from                = to;
    if(to != nullptr and to->gold > 100)
    {
      change(refused, refused + 1);
      from = before;
    }
  }
};

struct doubting_more : qt::object<doubting_more, doubting>
{
  [[= qt::prop{.compare = true}, = qt::depends<^^doubting::sum>]] bool even() const
  {
    return sum() % 2 == 0;
  }
};

struct comparing : qt::object<comparing>
{
  [[= qt::prop{}]] QPointer<store> from;
  qt::follow<^^from>               link{this};
  [[= qt::prop{}]] int             floor = 50;

  [[= qt::prop{.compare = true},
    = qt::depends<^^floor, qt::through<^^from, "gold">>]] bool rich() const
  {
    return from != nullptr and from->gold > floor;
  }
  [[= qt::prop{}, = qt::depends<^^floor, qt::through<^^from, "gold">>]] int above() const
  {
    return from != nullptr ? from->gold - floor : 0;
  }
  [[= qt::prop{.compare = true}, = qt::depends<^^rich>]] bool poor() const
  {
    return not rich();
  }
};

struct comparing_more : qt::object<comparing_more, comparing>
{
  [[= qt::prop{.compare = true}, = qt::depends<^^comparing::rich>]] bool wants() const
  {
    return not rich();
  }
};

/** @brief the holder in the base, and nothing but a compared property that follows it */
struct comparing_above : qt::object<comparing_above, first_level>
{
  qt::follow<^^first_level::from> link{this};
  [[= qt::prop{}]] int            own = 0;

  [[= qt::prop{.compare = true},
    = qt::depends<qt::through<^^first_level::from, "gold">>]] bool rich() const
  {
    return from != nullptr and from->gold > 50;
  }

  void turn(store* to_from, int to_own)
  {
    change(from, to_from, own, to_own);
  }
};

/** @brief a private holder below a property that anybody can assign */
class keeping : public qt::object<keeping>
{
  friend qt::access<keeping>;

  QPointer<store>     from_;
  qt::follow<^^from_> link_{this};

public:
  [[= qt::prop{}]] store* from() const
  {
    return from_;
  }
  [[= qt::prop{.compare = true},
    = qt::depends<^^from, qt::through<^^from_, "gold">>]] int gold() const
  {
    return from_ ? from_->gold : -1;
  }

private:
  [[= qt::setter<^^from>]] void setFrom(store* to)
  {
    from_ = to;
  }
};

/** @brief a signal that two properties share, heard for each property that names it */
struct ranged : qt::object<ranged>
{
  store                inside;
  qt::follow<^^inside> link{this};

  [[= qt::prop{},
    = qt::depends<qt::through<^^inside, "low">, qt::through<^^inside, "high">>]] int width() const
  {
    return inside.high - inside.low;
  }
};

/** @brief follows a class of moc, whose properties only have names */
struct playing : qt::object<playing>
{
  QPauseAnimation    clip;
  qt::follow<^^clip> link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^clip, "direction">>]] bool forward() const
  {
    return clip.direction() == QAbstractAnimation::Forward;
  }
  [[= qt::prop{}, = qt::depends<qt::through<^^clip, "objectName">>]] QString title() const
  {
    return clip.objectName();
  }
};

struct mistaken : qt::object<mistaken>
{
  QPauseAnimation    clip;
  qt::follow<^^clip> link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^clip, "directoin">>]] int never() const
  {
    return 0;
  }
};

struct mistaken_later : qt::object<mistaken_later>
{
  QPauseAnimation*   clip = nullptr;
  qt::follow<^^clip> link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^clip, "directoin">>]] int never() const
  {
    return 0;
  }
};

/** @brief the type of the holder depends on the parameter, as GCC asks */
template <typename T> struct generic : qt::object<generic<T>>
{
  [[= qt::prop{}]] std::conditional_t<true, store*, T> from = nullptr;
  qt::follow<^^from>                                   link{this};

  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const
  {
    return from ? from->gold : -1;
  }
};

/** @brief every value told of the property @p name, for as long as @p object lives */
template <typename Class, reflex::constant_string name> std::string& hear(Class& object)
{
  auto said = std::make_shared<std::string>();
  QObject::connect(&object, &Class::template propertyChanged<name>, &object, [said](auto value) {
    *said += std::to_string(value) + ' ';
  });
  return *said;
}
} // namespace reaching

using namespace reaching;

TEST_CASE("a holder that is replaced is followed anew before its dependents are told, once")
{
  store       a;
  store       b;
  buyer       x;
  std::string said;
  b.gold = 20;
  QObject::connect(&x, &buyer::from, [&] { said += "from "; });
  QObject::connect(&x, &buyer::price, [&] { said += "price "; });
  QObject::connect(&x, &buyer::propertyChanged<"left">, [&](int left) {
    said += "left " + std::to_string(left);
    said += " a" + std::to_string(a.heard_by()) + " b" + std::to_string(b.heard_by()) + ' ';
  });
  const auto after = [&said](auto&& act) {
    said.clear();
    act();
    return said;
  };

  CHECK(after([&] { a.set(a.gold, 11); }) == "");
  CHECK(after([&] { x.set(x.from, &a); }) == "from left 6 a1 b0 ");
  CHECK(after([&] { a.set(a.gold, 12); }) == "left 7 a1 b0 ");
  CHECK(after([&] { x.set(x.from, &b); }) == "from left 15 a0 b1 ");
  CHECK(after([&] { a.set(a.gold, 13); }) == "");
  CHECK(after([&] { b.set(b.gold, 21); }) == "left 16 a0 b1 ");
  CHECK(after([&] { x.turn(&a, 1); }) == "from price left 12 a1 b0 ");
  CHECK(after([&] { b.set(b.gold, 22); }) == "");
  CHECK(after([&] { a.set(a.gold, 14); }) == "left 13 a1 b0 ");
  CHECK(after([&] { x.set(x.price, 2); }) == "price left 12 a1 b0 ");
  CHECK(after([&] { x.set(x.from, nullptr); }) == "from left -1 a0 b0 ");
  CHECK(after([&] { a.set(a.gold, 15); }) == "");
}

TEST_CASE("the object that a holder left says nothing, even before the dependents are told")
{
  store a;
  store b;
  buyer x{&a};
  auto& said = hear<buyer, "left">(x);
  QObject::connect(&x, &buyer::from, [&] { a.set(a.gold, 50); });
  QObject::connect(&x, &buyer::from, [&] { b.set(b.gold, 30); });
  x.set(x.from, &b);
  CHECK(said == "25 ");
}

TEST_CASE("a holder filled by the constructor is followed from the start")
{
  store a;
  buyer x{&a};
  auto& said = hear<buyer, "left">(x);
  a.set(a.gold, 11);
  CHECK(said == "6 ");
}

TEST_CASE("a plain assignment of a holder needs an announcement")
{
  store a;
  late  told{a, true};
  late  untold{a, false};
  auto& heard = hear<late, "gold">(told);
  a.set(a.gold, 11);
  CHECK(heard == "11 ");

  auto& silent = hear<late, "gold">(untold);
  a.set(a.gold, 12);
  CHECK(silent == "");
  untold.announce(untold.from);
  a.set(a.gold, 13);
  CHECK(silent == "12 13 ");
}

TEST_CASE("one object in two holders tells what depends on each")
{
  store a;
  store b;
  pair  p;
  auto& left  = hear<pair, "of_left">(p);
  auto& right = hear<pair, "of_right">(p);
  p.set(p.left, &a);
  p.set(p.right, &a);
  CHECK(a.heard_by() == 2);
  left.clear();
  right.clear();
  a.set(a.gold, 11);
  CHECK(left == "11 ");
  CHECK(right == "11 ");
  p.set(p.left, &b);
  a.set(a.gold, 12);
  CHECK(left == "11 10 ");
  CHECK(right == "11 12 ");
}

TEST_CASE("a pointer, a smart pointer, a reference and a const pointer are holders")
{
  const auto hears = []<typename Holder>(store& from, Holder&& held) {
    holding<Holder> h{std::forward<Holder>(held)};
    CHECK(from.heard_by() == 1);
    from.set(from.gold, from.gold + 1);
    CHECK(h.reads == 1);
  };
  store a;
  hears.operator()<store*>(a, &a);
  hears.operator()<vault*>(a, &a);
  hears.operator()<store* const>(a, &a);
  hears.operator()<store const*>(a, &a);
  hears.operator()<store&>(a, a);
  hears.operator()<QPointer<store>>(a, &a);
  hears.operator()<std::shared_ptr<store>>(a, std::shared_ptr<store>{&a, [](store*) {}});
  CHECK(a.heard_by() == 0);
}

TEST_CASE("an object held as a member is followed")
{
  owning o;
  auto&  said = hear<owning, "twice">(o);
  o.inside.set(o.inside.gold, 4);
  CHECK(said == "8 ");
}

TEST_CASE("a change of another object tells each dependent once, after its inputs")
{
  store       a;
  watcher     w;
  std::string said;
  w.set(w.from, &a);
  QObject::connect(&w, &watcher::propertyChanged<"gold">, [&] { said += "gold "; });
  QObject::connect(&w, &watcher::propertyChanged<"worth">, [&] { said += "worth "; });
  QObject::connect(&w, &watcher::propertyChanged<"both">, [&] { said += "both "; });
  CHECK(a.heard_by() == 1);
  a.set(a.gold, 11);
  CHECK(said == "gold worth both ");
  said.clear();
  a.set(a.m_size, 2);
  CHECK(said == "worth both ");
}

TEST_CASE("the end of an object in a QPointer is a change")
{
  auto    a = std::make_unique<store>();
  watcher w;
  auto&   said = hear<watcher, "both">(w);
  w.set(w.from, a.get());
  a.reset();
  CHECK(said == "20 -2 ");

  store b;
  w.set(w.from, &b);
  b.set(b.gold, 1);
  CHECK(said == "20 -2 20 2 ");
}

TEST_CASE("an object made at the address of a dead one is followed")
{
  alignas(store) std::byte place[sizeof(store)];
  auto* const              first = new(place) store;
  buyer                    x{first};
  first->~store();
  auto* const second = new(place) store;
  x.set(x.price, 4);
  CHECK(second->heard_by() == 0);
  x.announce(x.from);
  CHECK(second->heard_by() == 1);

  further above;
  above.set(above.from, second);
  second->~store();
  auto* const third = new(place) store;
  above.from        = third;
  above.announce<"from">();
  CHECK(third->heard_by() == 1);
  third->~store();
  auto* const fourth = new(place) store;
  above.from         = nullptr;
  above.turn(fourth, 1);
  CHECK(fourth->heard_by() == 1);
  fourth->~store();
  auto* const fifth = new(place) store;
  above.from        = fifth;
  above.announce(above.from, above.own);
  CHECK(fifth->heard_by() == 1);

  comparing_above c;
  c.set(c.from, fifth);
  fifth->~store();
  auto* const sixth = new(place) store;
  c.from            = nullptr;
  c.turn(sixth, 1);
  CHECK(sixth->heard_by() == 2);
  sixth->~store();
}

TEST_CASE("an object made at the address of a dead one is followed behind a private QPointer")
{
  alignas(store) std::byte place[sizeof(store)];
  auto*                    first = new(place) store;
  keeping                  k;
  auto&                    said = hear<keeping, "gold">(k);
  k.setProperty<"from">(first);
  first->~store();
  CHECK(said == "10 -1 ");
  auto* const second = new(place) store;
  k.setProperty<"from">(second);
  CHECK(second->heard_by() == 1);
  second->set(second->gold, 11);
  CHECK(said == "10 -1 10 11 ");
  k.setProperty<"from">(nullptr);
  CHECK(second->heard_by() == 0);
  second->~store();
  CHECK(said == "10 -1 10 11 -1 ");
}

TEST_CASE("a pointer that dangles is not touched by what else is told")
{
  auto       a = std::make_unique<store>();
  holding_on x{a.get()};
  a.reset();
  x.set(x.price, 4);
  CHECK(x.left() == 4);
  x.set(x.from, nullptr);
}

TEST_CASE("the owner cuts its connections before its class is gone")
{
  store a;
  auto* w = new watcher;
  w->set(w->from, &a);
  int heard = -1;
  QObject::connect(w, &QObject::destroyed, [&] {
    heard = a.heard_by();
    a.set(a.gold, 11);
  });
  delete w;
  CHECK(heard == 0);
}

TEST_CASE("a slot deletes the owner, the other object or both")
{
  enum class victim
  {
    owner,
    other,
    both
  };
  for(const auto dies : {victim::owner, victim::other, victim::both})
  {
    for(const bool by_far : {true, false})
    {
      CAPTURE(int(dies));
      CAPTURE(by_far);
      auto* a    = new store;
      auto* w    = new watcher;
      auto* rest = new watcher;
      w->set(w->from, a);
      rest->set(rest->from, a);
      const QPointer live_a = a;
      const QPointer live_w = w;
      int            told   = 0;
      QObject::connect(w, &watcher::propertyChanged<"gold">, [&] {
        ++told;
        if(dies != victim::other)
        {
          delete std::exchange(w, nullptr);
        }
        if(dies != victim::owner)
        {
          delete std::exchange(a, nullptr);
        }
      });
      if(by_far)
      {
        a->set(a->gold, 11);
      }
      else
      {
        w->announce(w->from);
      }
      CHECK(told == (dies == victim::other ? 2 : 1));
      CHECK(live_w.isNull() == (dies != victim::other));
      CHECK(live_a.isNull() == (dies != victim::owner));
      CHECK(rest->gold() == (dies == victim::owner ? a->gold : -1));
      delete live_w.data();
      delete live_a.data();
      delete rest;
    }
  }
}

TEST_CASE("a slot of the signal followed deletes the owner before it hears")
{
  store a;
  auto* w = new watcher;
  QObject::connect(&a, &store::propertyChanged<"gold">, [&] { delete std::exchange(w, nullptr); });
  w->set(w->from, &a);
  a.set(a.gold, 11);
  CHECK(w == nullptr);
}

TEST_CASE("a holder of a base is followed by the class above it")
{
  store   a;
  further f;
  auto&   gold = hear<further, "gold">(f);
  auto&   more = hear<further, "more">(f);
  f.set(f.from, &a);
  a.set(a.gold, 11);
  CHECK(gold == "10 11 ");
  CHECK(more == "11 12 ");
  f.set(f.from, nullptr);
  a.set(a.gold, 12);
  CHECK(more == "11 12 0 ");
}

TEST_CASE("two classes of one object follow the same holder")
{
  store        a;
  second_level s;
  auto&        one = hear<second_level, "one">(s);
  auto&        two = hear<second_level, "two">(s);
  s.set(s.from, &a);
  CHECK(a.heard_by() == 2);
  a.set(a.gold, 11);
  CHECK(one == "10 11 ");
  CHECK(two == "20 22 ");
}

TEST_CASE("a computed property is reached through several objects")
{
  chained a;
  chained b;
  chained c;
  b.set(b.next, &c);
  a.set(a.next, &b);
  auto& said = hear<chained, "total">(a);
  c.set(c.own, 5);
  CHECK(said == "7 ");
  b.set(b.next, nullptr);
  CHECK(said == "7 1 ");
  c.set(c.own, 6);
  CHECK(said == "7 1 ");
}

TEST_CASE("two objects that follow each other stop when the values do")
{
  mutual a;
  mutual b;
  a.leads = true;
  a.set(a.other, &b);
  b.set(b.other, &a);
  a.told     = 0;
  b.told     = 0;
  auto& said = hear<mutual, "level">(b);
  a.set(a.own, 5);
  CHECK(b.level() == 5);
  CHECK(said.starts_with("5 "));
  CHECK(a.told <= 3);
  CHECK(b.told <= 3);
  QObject::connect(&b, &mutual::propertyChanged<"level">, [&](int level) {
    if(level < 9)
    {
      a.set(a.own, level + 1);
    }
  });
  a.set(a.own, 6);
  CHECK(a.own == 9);
  CHECK(said.ends_with("9 "));

  mutual self;
  self.leads = true;
  self.set(self.other, &self);
  self.told = 0;
  self.set(self.own, 3);
  CHECK(self.told <= 3);
}

TEST_CASE("a slot deletes one of two objects that follow each other, at any round")
{
  for(const int last : {1, 2, 3})
  {
    CAPTURE(last);
    twofold a;
    auto*   b = new twofold;
    a.leads   = true;
    a.set(a.other, b);
    b->set(b->other, &a);
    int told = 0;
    QObject::connect(b, &twofold::propertyChanged<"level">, [&] {
      if(++told == last)
      {
        delete std::exchange(b, nullptr);
      }
    });
    a.set(a.own, 5);
    CHECK(told == (last < 3 ? last : 2));
    delete b;
  }
}

TEST_CASE("a setter that takes the holder back leaves the object that stays followed")
{
  store a;
  store rich;
  rich.gold = 200;
  doubting d;
  auto&    said = hear<doubting, "sum">(d);
  d.set(d.from, &a);
  CHECK(said == "10 ");
  d.set(d.from, &rich);
  CHECK(d.from == &a);
  CHECK(said == "10 201 11 ");
  CHECK(rich.heard_by() == 0);
  CHECK(a.heard_by() == 1);
  rich.set(rich.gold, 201);
  a.set(a.gold, 12);
  CHECK(said == "10 201 11 13 ");
}

TEST_CASE("a compared dependent stays silent for a new object with the same value, and follows it")
{
  store     a;
  store     b;
  comparing c;
  auto&     rich  = hear<comparing, "rich">(c);
  auto&     above = hear<comparing, "above">(c);
  c.set(c.from, &a);
  c.set(c.from, &b);
  CHECK(rich == "");
  CHECK(above == "-40 -40 ");
  CHECK(a.heard_by() == 0);
  CHECK(b.heard_by() == 1);
  b.set(b.gold, 60);
  CHECK(rich == "1 ");
  c.set(c.from, &a);
  CHECK(rich == "1 0 ");
}

TEST_CASE("a compared dependent alone on a holder follows each new object, told or not")
{
  store           a;
  store           b;
  comparing_above c;
  auto&           rich = hear<comparing_above, "rich">(c);
  c.set(c.from, &a);
  c.set(c.from, &b);
  CHECK(rich == "");
  CHECK(a.heard_by() == 0);
  CHECK(b.heard_by() == 2);
  b.set(b.gold, 60);
  CHECK(rich == "1 ");
  c.set(c.from, nullptr);
  CHECK(rich == "1 0 ");
  CHECK(b.heard_by() == 0);
}

TEST_CASE("a compared dependent misses the news of an object that a slot on it replaces")
{
  store          a;
  store          b;
  comparing_more c;
  QObject::connect(&a, &store::propertyChanged<"gold">, [&] {
    if(a.gold == 3)
    {
      c.set(c.from, &b);
    }
  });
  auto& rich  = hear<comparing_more, "rich">(c);
  auto& above = hear<comparing_more, "above">(c);
  auto& wants = hear<comparing_more, "wants">(c);
  a.set(a.gold, 60);
  c.set(c.from, &a);
  CHECK(rich == "1 ");
  CHECK(wants == "0 ");
  a.set(a.gold, 3);
  CHECK(above == "10 -40 ");
  CHECK(rich == "1 ");
  CHECK(wants == "0 ");
  b.set(b.gold, 11);
  CHECK(rich == "1 0 ");
  CHECK(wants == "0 1 ");
}

TEST_CASE("a compared dependent is told its value when a setter takes the holder back")
{
  for(const int kept : {10, 11})
  {
    for(const int tried : {200, 201})
    {
      CAPTURE(kept);
      CAPTURE(tried);
      store a;
      store rich;
      a.gold    = kept;
      rich.gold = tried;
      doubting_more d;
      d.set(d.from, &a);
      bool odd  = d.odd();
      bool even = d.even();
      QObject::connect(&d, &doubting_more::propertyChanged<"odd">, [&](bool to) { odd = to; });
      QObject::connect(&d, &doubting_more::propertyChanged<"even">, [&](bool to) { even = to; });
      d.set(d.from, &rich);
      CHECK(d.from == &a);
      CHECK(odd == d.odd());
      CHECK(even == d.even());
    }
  }
}

TEST_CASE("a compared dependent does not miss the end of an object in a QPointer")
{
  auto      a = std::make_unique<store>();
  comparing c;
  a->gold = 60;
  QObject::connect(a.get(), &QObject::destroyed, [&] { c.set(c.floor, 1); });
  c.set(c.from, a.get());
  auto& rich = hear<comparing, "rich">(c);
  a.reset();
  CHECK(rich == "0 ");

  store b;
  c.set(c.from, &b);
  b.set(b.gold, 60);
  CHECK(rich == "0 1 1 ");
}

TEST_CASE("a signal that several properties share is followed")
{
  ranged r;
  auto&  said = hear<ranged, "width">(r);
  r.inside.stretch(0, 9);
  CHECK(said == "9 9 ");
}

TEST_CASE("a property of a moc class is followed by its name")
{
  playing     p;
  std::string said;
  QObject::connect(
      &p, &playing::propertyChanged<"forward">, [&](bool on) { said += on ? "on " : "off "; });
  QObject::connect(&p, &playing::propertyChanged<"title">, [&](QString const& title) {
    said += title.toStdString() + ' ';
  });
  p.clip.setDirection(QAbstractAnimation::Backward);
  p.clip.setObjectName("intro");
  CHECK(said == "off intro ");
}

TEST_CASE("a name that a moc class does not have is reported when it is followed")
{
  static QString reported;
  auto* const    before = qInstallMessageHandler(
      [](QtMsgType, QMessageLogContext const&, QString const& text) { reported = text; });
  const QString expected =
      "reflex.qt: QPauseAnimation has no property directoin with a notify signal to follow";
  mistaken m;
  CHECK(std::exchange(reported, {}) == expected);
  mistaken_later later;
  CHECK(reported == expected);
  qInstallMessageHandler(before);
}

TEST_CASE("a class template follows a holder whose type depends on its parameter")
{
  store        a;
  generic<int> g;
  auto&        said = hear<generic<int>, "gold">(g);
  g.set(g.from, &a);
  a.set(a.gold, 11);
  CHECK(said == "10 11 ");
}

namespace reaching::bad
{
struct unfollowed : qt::object<unfollowed>
{
  [[= qt::prop{}]] store*                                          from = nullptr;
  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const;
};

struct followed_below : qt::object<followed_below, first_level>
{
  [[= qt::prop{}, = qt::depends<qt::through<^^first_level::from, "gold">>]] int gold() const;
};

struct followed_twice : qt::object<followed_twice>
{
  store*                                                           from = nullptr;
  qt::follow<^^from>                                               one;
  qt::follow<^^from>                                               two;
  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const;
};

struct through_function : qt::object<through_function>
{
  store*                                                           from() const;
  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const;
};

struct through_foreign : qt::object<through_foreign>
{
  [[= qt::prop{}, = qt::depends<qt::through<^^buyer::from, "gold">>]] int gold() const;
};

struct unreached : qt::object<unreached>
{
  [[= qt::prop{}, = qt::depends<^^vault::gold>]] int gold() const;
};

template <typename T> struct uninstantiated : qt::object<uninstantiated<T>>
{
  [[= qt::prop{}]] store*                                          from = nullptr;
  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const;
};

struct hidden : qt::object<hidden>
{
  static consteval auto holder()
  {
    return ^^from;
  }

private:
  store*             from = nullptr;
  qt::follow<^^from> link;
};

struct holds_number : qt::object<holds_number>
{
  int                 count = 0;
  qt::follow<^^count> link;
};

class only_declared;

struct holds_declared : qt::object<holds_declared>
{
  only_declared*                                                   from = nullptr;
  qt::follow<^^from>                                               link;
  [[= qt::prop{}, = qt::depends<qt::through<^^from, "gold">>]] int gold() const;
};

struct through_beside : qt::object<through_beside>
{
  store*                                                                    from = nullptr;
  qt::follow<^^from>                                                        link;
  [[= qt::prop{}]] int                                                      own = 0;
  [[= qt::prop{}, = qt::depends<^^own>, = qt::through<^^from, "gold">]] int gold() const;
};

struct level_gadget : qt::gadget<level_gadget>
{
  [[= qt::prop{}]] int level = 0;
};

struct with_gadget : qt::object<with_gadget>, level_gadget
{
  [[= qt::prop{}]] int own   = 0;
  int                  plain = 0;
};

struct on_gadget : qt::gadget<on_gadget>
{
  store*             from = nullptr;
  qt::follow<^^from> link;
};

consteval auto by_name(std::meta::info Class, char const* name)
{
  return qtd::resolve_far(Class, {^^buyer::from, reflex::meta::null, name});
}

consteval auto by_reflection(std::meta::info Class, std::meta::info property)
{
  return qtd::resolve_far(Class, {^^buyer::from, property, ""});
}
} // namespace reaching::bad

TEST_CASE("a through or a follow that cannot be honoured is rejected by name")
{
  namespace bad = reaching::bad;
  consteval
  {
    REFLEX_CONSTEVAL_NOTHROW(qtd::validate_properties(^^buyer));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property gold of unfollowed depends through from, and unfollowed does not follow it; "
        "declare qt::follow<^^from> from_link{this} below from",
        qtd::validate_properties(^^bad::unfollowed));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "and followed_below does not follow it", qtd::validate_properties(^^bad::followed_below));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "followed_twice has more than one qt::follow<^^from>; keep one",
        qtd::validate_properties(^^bad::followed_twice));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "which is no data member of through_function",
        qtd::validate_properties(^^bad::through_function));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "which is no data member of through_foreign",
        qtd::validate_properties(^^bad::through_foreign));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "which GCC leaves a member of the template",
        qtd::validate_properties(^^bad::uninstantiated<int>));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "which is no property of unreached; name the member that holds the reaching::vault, "
        "qt::through<^^holder, ^^reaching::vault::gold>, and declare a qt::follow<^^holder>",
        qtd::validate_properties(^^bad::unreached));

    REFLEX_CONSTEVAL_THROWS_WITH(
        "the property gold of through_beside carries a qt::through of its own; write it inside "
        "qt::depends<...>",
        qtd::validate_properties(^^bad::through_beside));

    REFLEX_CONSTEVAL_NOTHROW(bad::by_name(^^store, "gold"));
    REFLEX_CONSTEVAL_NOTHROW(bad::by_name(^^store, "objectName"));
    REFLEX_CONSTEVAL_NOTHROW(bad::by_name(^^QPauseAnimation, "anything"));
    REFLEX_CONSTEVAL_NOTHROW(bad::by_reflection(^^store, ^^vault::gold));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "names gould, and reaching::store has no property of that name",
        bad::by_name(^^store, "gould"));
    REFLEX_CONSTEVAL_THROWS_WITH("is published as size", bad::by_name(^^store, "m_size"));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "names limit, which is constant and never changes", bad::by_name(^^store, "limit"));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "names quiet, which publishes no notify signal", bad::by_name(^^store, "quiet"));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "a gadget without signals", bad::by_name(^^bad::with_gadget, "level"));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "which is no member of it", bad::by_reflection(^^store, ^^buyer::price));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "annotate it with prop{}",
        bad::by_reflection(^^bad::with_gadget, ^^bad::with_gadget::plain));
    REFLEX_CONSTEVAL_THROWS_WITH(
        "give the name of the property, as in Q_PROPERTY",
        bad::by_reflection(^^QPauseAnimation, ^^QPauseAnimation::setDuration));

    REFLEX_CONSTEVAL_NOTHROW(qtd::check_follow<buyer, ^^buyer::from>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "which has to declare it, once; write {this}",
        qtd::check_follow<further, ^^reaching::base::from>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "names no data member of pair", qtd::check_follow<pair, ^^buyer::from>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "add 'friend reflex::qt::access<reaching::bad::hidden>;'",
        qtd::check_follow<bad::hidden, bad::hidden::holder()>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "names a member of type int, which neither is nor points to a QObject",
        qtd::check_follow<bad::holds_number, ^^bad::holds_number::count>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "holds a reaching::bad::only_declared, which is only declared here; define the constructor "
        "of holds_declared where the class is complete",
        qtd::check_follow<bad::holds_declared, ^^bad::holds_declared::from>());
    REFLEX_CONSTEVAL_THROWS_WITH(
        "which is no qt::object and has no property to announce",
        qtd::check_follow<bad::on_gadget, ^^bad::on_gadget::from>());
  }
}
