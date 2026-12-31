# Relationships

A relationship declares two roles. Here each child has at most one parent,
and a parent can have many children. A join names the role to visit, so
joining `child` selects parents and gives each parent a range of children.

```cpp
#include <iostream>
#include <span>

#include <ant/database.hpp>

struct parent;
struct child;
struct parenthood : ant::rel<ant::one<parent>, ant::many<child>> {};
struct age { int years; };

static_assert(ant::relation<parenthood>);
static_assert(ant::component<age>);

int main()
{
    ant::schema::builder schema;
    schema.define<parenthood>().define<age>();
    ant::database db{schema.build()};
    ant::batch changes{db.schema()};

    using setup = ant::changeset_of<ant::create, ant::attach<age>, ant::link<parenthood>>;
    db.execute([](setup cs) {
        auto p = cs.create();
        auto c = cs.create();
        cs.attach<age>(c, 8);
        cs.link<parenthood, parent, child>(p, c);
    }, changes);
    db.flush(std::span{&changes, 1});

    using families = ant::query_of<ant::join<parenthood, child, const age>>;
    db.execute([](families parents) {
        for (auto family : parents)
        {
            for (auto member : family.join<parenthood, child>())
            {
                std::cout << member.get<age>().years << '\n'; // 8
            }
        }
    });
}
```

Only parents with at least one child carrying `age` match this query.
The reverse join, `ant::join<parenthood, parent>`, gives each matching
child a single parent row.

For generic code, include `<ant/concepts.hpp>` and use `template<ant::component T>`
or `template<ant::relation T>`. Both concepts ignore cv-qualifiers and references.
`ant::relation` recognizes types derived directly or indirectly from `ant::rel`.
`ant::component` excludes those types. It does not check whether a type can
be stored or has been registered in a schema.

Use `ant::relation_traits<parenthood>` from `<ant/relation_traits.hpp>` to
inspect the roles and cardinalities. The declaration syntax in `<ant/rel.hpp>`
stays the same.

See the [relationship architecture](../architecture/relation.md) for the
rules governing roles, cardinality, and joins.
