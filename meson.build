project(
    'emberbit',
    'c',
    default_options: [
        'c_std=c11',
        'warning_level=3',
    ],
)
executable(
    'emberbit',
    ['main.c', 'lexer.c', 'parser.c', 'strpool.c', 'objpool.c', 'interpreter.c',
     'builtins.c'],
)