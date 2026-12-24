# Struct

A `struct` groups several values, and the Functions that work with them, into one type.

## Syntax

```mana
struct TypeName
{
    members
}
```

Example:

```mana
struct Status
{
    int hp;
    int mp;
}
```

It is used as a variable.

```mana
actor StatusExample
{
    action main()
    {
        Status status;
        status.hp = 100;
        status.mp = 20;
    }
}
```

## Member variables

Variables can be declared inside a Struct.

```mana
struct CharacterData
{
    string name;
    int level;
    float speed;
    Actor owner;
}
```

A Struct can also have another Struct as a member.

```mana
struct Position
{
    float x;
    float y;
}

struct Unit
{
    Position position;
    int hp;
}

actor UnitExample
{
    action main()
    {
        Unit unit;
        unit.position.x = 10.0;
        unit.hp = 100;
    }
}
```

Members are referred to with `.`.

Members can only be accessed through a variable. To use a member of the return value of a Function, assign it to a variable first.

```mana
Position position = GetPosition();
print("%f\n", position.x);
```

## Member Functions

Ordinary Functions can be defined inside a Struct.

```mana
struct Counter
{
    int value;

    void reset()
    {
        value = 0;
    }
}

actor CounterExample
{
    action main()
    {
        Counter counter;
        counter.reset();
    }
}
```

Inside a member Function, the member variables and member Functions of the same Struct can be used without `this.`. A name is looked up in the following order.

1. Local variables and parameters
2. Members of the Struct
3. Global variables and Functions

The first match is used, whether it is a variable or a Function. For example, a member variable `level` hides a global Function `level()`, and calling it is an error.

If a local variable or parameter has the same name as a member, use `this.` to refer to the member.

```mana
struct Health
{
    int value;

    void set(int value)
    {
        this.value = value;
    }
}
```

In the current compiler, a Struct's member Function can contain ordinary Mana code too. For example, it can take an Actor as an argument and send it a Request.

```mana
struct Helper
{
    void call(Actor target)
    {
        request(1, target->talk());
    }
}
```

## Native member Functions

`native` Functions can also be declared inside a Struct.

```mana
struct Transform
{
    native void reset();
}

actor TransformExample
{
    action main()
    {
        Transform transform;
        transform.reset();
    }
}
```

The syntax on the calling side is the same as for an ordinary member Function.

For how it maps to the C++ side, see [Native Function](./reference-native.md) and [Native Functions Integration](../integration/integration-native-functions.md).

## Comparison

Structs of the same type can be compared by their contents with `==` and `!=`. They are equal when all of their members are equal.

```mana
Position start;
Position goal;

if (start == goal)
{
    print("arrived\n");
}
```

| Type of the member | Compared by |
| --- | --- |
| Integer, `bool` | Value |
| `float` | Value. `0.0` equals `-0.0` |
| `string` | Text |
| `Actor` | Whether it is the same Actor instance |
| Struct, array | Each element, in the same way as this table |

`<`, `<=`, `>`, and `>=` cannot be used.

## How Struct and Actor differ

A Struct is a data type that groups values. Unlike an Actor, it does not become an independent unit that runs Actions.

| Struct | Actor |
| --- | --- |
| A data type | A unit of execution |
| Can have Functions | Can have Actions and state |
| Not a Request target | Is a Request target |
| Held as a variable | The VM manages the Actor instance |

## Related topics

- [Function](./reference-functions.md)
- [Actor](./reference-actor.md)
- [Native Function](./reference-native.md)
