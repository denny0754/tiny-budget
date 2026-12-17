# C++ Code Project Guidelines

## Background

This document defines rules on how C++ code should be written and formatted, aiming at having an easy to read code-base.

## Header Files

Generally speaking, every `.cpp` files should have an associated `.hpp` file. There are few exception to this rule: unit-tests or files that contain `main()`.

### The `#define` Guard

All headers(`.hpp`) should have `#define` guards to prevent multiple inclusion. The format of the guard name should be:

```cpp
#define TB_{PATH}_{FILE}_HPP
```

> If {FILE} has multiple words, each word should be separated by a `_`.

For example, the file `src/foo/FuzzyBar.hpp` should have the following guard:

```cpp
#ifndef TB_FOO_FUZZY_BAR_HPP
#define TB_FOO_FUZZY_BAR_HPP

...

#endif
```

### Include what you use

If a source, or header file refers to a symbol somewhere else, the file should directly include a header file that provides the declaration or definition of that symbol.

Do not rely on transitive inclusion.

### Orders of `#include`

`#include` directives should be ordered in the order _Project Headers_, _Standard Headers_ and _External Headers_.

Example:

```cpp
// Project Headers
#include "tb/foo/bar.hpp"

// Standard Headers
#include <string>

// External Headers
#include <imgui.h>
```

## Scoping

### Namespaces

With few exceptions, place code in a namespace. Do not use using-directives (e.g., using namespace foo). Do not use inline namespaces.

Project namespaces should start with `tb` followed by the component name.

## Classes and Structs

### Structs vs. Classes

Use a `struct` only for passive objects that carry data; everything else is a `class`.

Fields of a `struct` are public.

Fields of a `class` are private.

### Class Constructors

Class constructors should stay simple. Complex initialization logic should be defined in dedicated methods (e.g.: `Init()`), allowing the caller to verify the initialization success effectevely.

### Struct Constructors

Struct constructors should be defined only to initialize data using initializer lists, or, in some exception, perform evaluations on data.

Struct constructors should not have parameters not defined inside the struct itself.

```cpp
// Good
struct Foo
{
public:
	Foo(int x, int y)
		: my_var_x(x)
		, my_var_y(y)
	{
	
	}

	int my_var_x;
	int my_var_y;
}; // st Foo

// Bad - Constructor has an extra parameter not defined in struct.
struct Foo
{
public:
	Foo(int x, int y, bool flag)
		: my_var_x(x)
		, my_var_y(y)
	{
		if(flag)
		{
			my_var_x = x * y;
		}
		my_var_y = y;
	}

	int my_var_x;
	int my_var_y;
}; // st Foo
```

## Naming Conventions

### File Names

File names should all be in Pascal Case.

C++ files should have a `.cpp` filename extension.

Header files should have a `.hpp` filename extension.

In general, make your filenames very specific. A very common case is the pair of files `Foo.hpp` and `Foo.cpp` defining class `Foo`.

### Class Names

Class names should all be in Pascal Case and use singularity.

Classes that starts with a letter are strictly banned. If the letter represents a word abbreviation, prefer the user of the word. A very common example is the letter `I` that commonly abbreviates the word `Interface`.

```cpp
// Good
class FooBar
{
public:
	...
}; // cl FooBar

// Good
class Foo
{
public:
	...
}; // cl Foo

// Bad - `I` may create confusion.
class IFoo
{
public:
	...
}; // cl IFoo

// Good - `I` is replaced by its abbreviated word.
class InterfaceFoo
{
public:
	...
}; // cl InterfaceFoo
```

### Struct Names

Structs follow the same naming convention as classes.

### Function Names

Function names should all be in Pascal Case.

```cpp
// Good
class Foo
{
public:
	bool InitializeBar();
}; // cl Foo
```

### Constant Names

Variables declared `constexpr` or `const`, and whose value is fixed for the duration of the program, are named with a leading `k` followed by mixed case. Underscores can be used as separators in the rare cases where capitalization cannot be used for separation. For example:

```cpp
const int kMaxThread = 8;
const int kMigrationVersion_1_0 = 24;  // Migration Version 1.0
```

### Macro Names

Macros name should be named with all capital letters and underscores, all prefixed with "TB_".

General rule is to use meaninful name for macros. Overuse of macros is banned. An accepted use of macros if for logics oftenly used (e.g. Logging) and logics that should be disabled/enabled based on build type(Release or Debug).

```cpp
#define TB_LOG_CORE_INF(...)
```

### Template Parameter Names

Template parameter names should all be in Pascal Case and use singularity.

Parameters that starts with a letter are strictly banned. If the letter represents a word abbreviation, prefer the user of the word. A very common example is the letter `I` that commonly abbreviates the word `Interface`.

```cpp
// Good
template<class EventType>
void Foo(const EventType& event);

// Bad - Use of generic template parameter name
template<class T>
void Foo(const T& event);

// Bad - Use of one letter abbreviation
template<class EType>
void Foo(const EType& event);
```

### Aliases

The name for an alias follows the same principles as any other new name.
Abbreviations can be used, but they need to be understandable. Exceptions apply.

```cpp
// Good - `Fnc` is understandable that it refers to `Function`
using FncCallback = std::function<void()>;

// Good
using FunctionCallback = std::function<void()>;

// Bad
using FCallback = std::function<void()>;

// Good - Exception - Standard already use letter `U` to define unsigned.
using UInt64 = unsigned int;
```

### Namespace Names

Namespace names should all be in lower case letters and should not be too long. Use of abbreviation is permitted, as long as the abbreviations tells what the namespace groups.

Namespace declaration should be in a single line.

```cpp
// Good - `ui` represents User Interface
//		   Namespace contains graphics components.
namespace tb::ui
{
...
} // ns tb::ui

// Ok - Name could be abbreviated in `db`. This is accettable.
namespace tb::database
{
...
} // ns tb::database

// Bad - declaration in multiple line is banned
namespace tb
{
namespace ui
{
...
} // ns ui
} // ns tb
```

## Comments

### Comment Style

Use of comments does not have specific rules.

`//` should be used for comments that describe a code or define a tag(TODO,NOTE,IMPORTANT,OPTIMIZE,...).

>Note: When using tags, no space between the tag and `//`. Tag should always end with a colon and a space after that. If the comment is too long, split it and align the new line comment with the main comment.

`/**/` should be used for class, method, function descriptions.

```cpp
/**
 * @brief Short description of what this function does.
 * @param param Short Parameter description
 */
void Foo(int param)
{
	//TODO: This function should calculate Bar		// Good
	// TODO This function should calculate Bar		// Bad - Space after `//`, no colon.

	//TODO: This is a very long comment that should
	//		describe a very long issue.
}
```

An exception for the `/**/` comment type, is when quiting a known issue or to refer a documentation.
A link in this case is mandatory. The quoted comment should be a short description or summary.
The link should point to the full documentation. Quoted comment must always start with a `>>`.

```cpp
/*
    Note(https://www.webtoolkit.eu/wt/doc/reference/html/structWt_1_1Dbo_1_1dbo__traits.html):
    >> The safe pattern to define traits is before the class definition,
    >> based on a forward declaration. This is necessary since the persist()
    >> function relies on this specialization.
*/
```


## Formatting

### Function Declarations and Definitions

Return type on the same line as function name. If only one parameter is declared, same line as function name, multiple lines otherwise.

```cpp
// Good
ReturnType ClassName::FunctionName(Type parameter1)
{
	DoSomething();
}

// Good
ReturnType ClassName::FunctionName(
	Type parameter1,
	Type parameter2
)
{
	DoSomething();
}
```

### Lambda Expressions

Any lambda expression should have the following format:

```cpp
// Lambda expression declared and assigned to a local variable
int x = 10;
auto fnc = [&x](int n) -> int
{						// Opening parenthesis on new line
	return n*x;
};						// Closing parenthesis on new line

// Lambda expression passed on functions
bar(					// Lambda should go to a new line
	[](int y) -> int	// Capture closure, parameters and return type on the same line
	{					// Opening parenthesis on new line
		return y*2;
	}					// Closing parenthesis on new line
);
```

A named lambda is always preferred:
```cpp
auto do_something = [](int x) -> bool
{
	...
}; // lm do_something

Bar::Foo(do_something);
```

### Function Calls

Function that accept one parameter should stay on a single line, with some exceptions.

Function with more than one parameter should be broken up into multiple lines.

```cpp
auto result = DoSomething(argument1);

auto result = DoSomething(
	argument1,
	argument2
);

// Functions that accept lambdas, always stay on multiple lines
auto result = DoSomething(
	[...](...) {
		...
	}
);

// Makes the action more readable
auto result = DoSomething(
	std::bind_front(&Foo::Bar, this);
);
```

### Preprocessor Directives

The hash mark that starts a preprocessor directive should always be at the beginning of the line.

Even when preprocessor directives are within the body of indented code, the directives should start at the beginning of the line.

Directives should have a blank line before and after.

```cpp
// Good
void bar()
{
	DoSomething();
						// Good - Blank line after directive
#if DEBUG				// Good - Starts at the beginning of the line
	Log();
#endif
						// Good - Blank line after directive
	DoSomethingElse();
}

// Bad
void bar()
{
	DoSomething();		// Bad - No blank line before directive
	#if DEBUG			// Bad - Indented with the code. Should stay at the start of the line.
	Log();
	#endif
	DoSomethingElse();	// Bad - No blank line after directive
}
```

### Class Format

It is common for classes to use all three access modifiers: `public`, `protected` and `private`.

Definition of access modifiers follow this order: `public`, `protected`, `private`.

```cpp
class Foo
{
public:
	...

protected:
	...

private:
	...
}; // cl Foo
```

Members of each access modifier follow the same order: Constructors, Methods, Members.

> Note: If a class defines a public member variable, consider whether a struct is more feasible.

`protected` members should be used to define functions used by derived classes. Variables are banned from being defined in the protected scope. Access to private variables by the derived class, should be given with a dedicated protected method.

```cpp
// Bad - Consider using a Struct instead
class Foo
{
public:

	Foo() = default;

	int MyVar;
}; // cl Foo

// Bad - Variables shuld not be access by their names directly.
class Base
{
public:
	Base() = default;

protected:
	int m_myVar;
};

// Good - Variable defined as private with protected access method.
class Base
{
public:
	Base() = default;

protected:
	int GetMyVar();

private:
	int m_myVar;
};
```

Base classes are common and extra rules apply.

Constructors and Destructors should be defined as `default`, except on some exceptions.
Destructor should be defined as `virtual`.

```cpp
// Good
class Base
{
public:
	Base() = default;

	virtual ~Base() = default;

}; cl // Base

// Good
class Base
{
public:
	Base(int x)
		: m_x(x)
	{
	
	}

	virtual ~Base() = default;

	int GetX();

	virtual void DoSomething() = 0;

private:
	int m_x;
}; // cl Base
```

### Struct Format

Structs have mostly public members. There are some, but very rare, exceptions to the rule.

Definition of struct members follow this order: Constructor, Method, Member, Private Method, Private Member.

Because structs are only used as storage types, `protected` members have no use. Private members are rarely used and only exceptions apply.

Methods are use PascalCase. Variables use snake_case.

Use of `public` keyword in struct is not necessary, but not banned.

```cpp
struct Foo
{
	Foo(int var)
		: my_var(var)
	{
	
	}

	bool ValidateMyVar()
	{
		if(my_var > 0 && my_var <= 10)
		{
			return true;
		}
		return false;
	}

	int my_var;

}; // st Foo
```

> Note on private membership exceptions: Private methods on structs may be used if a logic inside a public method needs to be shortened to make the code more readable. This exception is valid only if the support method does not need to be exposed. Private variables are even more rare, thus difficult to define an exception case.

### Empty Constructors

For constructors that accept parameters and are set with an initializer list, the body of the Constructor needs to have its parentheses on two lines, and an empty line between the two.

```cpp
// Good - This is the only good option.
// Other variants are banned.
Foo::Foo(int x, int y)
	: m_x(x)
	, m_y(y)
{

}
```

### Constructor Initializer List

Constructor initializer list are on one line only if one parameter exists. On constructors that
takes 2+ parameters, fields are initialized each per line.

For 2+ parameters, the comma is placed on the new line with the same indentation as the colon.

```cpp
Foo::Foo(int x, int y)
	: m_x(x)
	, m_y(y)
{
	...
}

Bar::Bar(int x)
	: m_x(x)
{
	...
}
```

### Namespace Formatting

The content of namespaces are not indented.

```cpp
namespace tb
{

class MyClass
{
...
}; // cl MyClass

} // ns tb
```

### Pointer and Reference Expressions

No spaces around period or arrow. Pointer operators do not have trailing spaces.

The following are examples of correctly-formatted pointer and reference expressions:

```cpp
x = *p;
p = &x;
x = r.y;
x = r->y;
```

When referring to a pointer or reference (variable declarations or definitions, arguments, return types, template parameters, etc.), you must not place a space before the asterisk/ampersand. Use a space to separate the type from the declared name (if present).

```cpp
char* c;
const std::string& GetName();
std::vector<char*> v;
```