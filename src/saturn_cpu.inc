/* Saturn instruction decoder and register arithmetic.
 * Adapted (GPL v2) from x48 by Eddie C. Dost, G. Allen Morris III and
 * x48ng 0.51.2 by Gwenhael Le Moine. Changes: APCEX/CPCEX fixed, cycle costs
 * added, SHUTDN and memory mapping moved to engine.c. */
#define NB_FIELDS 19
static int start_fields[ NB_FIELDS ] = { -1, 0, 2, 0, 15, 3, 0, 0, -1, 0, 2, 0, 15, 3, 0, 0, 0, 0, 0 };

static int end_fields[ NB_FIELDS ] = { -1, -1, 2, 2, 15, 14, 1, 15, -1, -1, 2, 2, 15, 14, 1, 4, 3, 2, 0 };

static int get_start( int code )
{
    int s;

    if ( ( s = start_fields[ code ] ) == -1 )
        s = saturn.p;

    cyc -= s - 1;
    return s;
}

static int get_end( int code )
{
    int e;

    if ( ( e = end_fields[ code ] ) == -1 )
        e = saturn.p;

    cyc += e;
    return e;
}

static void add_register( unsigned char* res, unsigned char* r1, unsigned char* r2, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int c = 0;

    for ( int i = s; i <= e; i++ ) {
        t = r1[ i ] + r2[ i ] + c;
        if ( t < ( int )saturn.hexmode ) {
            res[ i ] = t & 0xf;
            c = 0;
        } else {
            res[ i ] = ( t - saturn.hexmode ) & 0xf;
            c = 1;
        }
    }

    saturn.carry = c ? 1 : 0;
}

static void add_p_plus_one( unsigned char* r )
{
    int t;
    int s = 0;
    int e = 4;
    int c = saturn.p + 1;

    for ( int i = s; i <= e; i++ ) {
        t = r[ i ] + c;
        if ( t < 16 ) {
            r[ i ] = t & 0xf;
            c = 0;
        } else {
            r[ i ] = ( t - 16 ) & 0xf;
            c = 1;
        }
    }

    saturn.carry = c ? 1 : 0;
}

static void sub_register( unsigned char* res, unsigned char* r1, unsigned char* r2, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int c = 0;

    for ( int i = s; i <= e; i++ ) {
        t = r1[ i ] - r2[ i ] - c;
        if ( t >= 0 ) {
            res[ i ] = t & 0xf;
            c = 0;
        } else {
            res[ i ] = ( t + saturn.hexmode ) & 0xf;
            c = 1;
        }
    }
    saturn.carry = c ? 1 : 0;
}

static void complement_2_register( unsigned char* r, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int c = 1;
    int carry = 0;

    for ( int i = s; i <= e; i++ ) {
        t = ( saturn.hexmode - 1 ) - r[ i ] + c;
        if ( t < ( int )saturn.hexmode ) {
            r[ i ] = t & 0xf;
            c = 0;
        } else {
            r[ i ] = ( t - saturn.hexmode ) & 0xf;
            c = 1;
        }
        carry += r[ i ];
    }

    saturn.carry = carry ? 1 : 0;
}

static void complement_1_register( unsigned char* r, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ ) {
        t = ( saturn.hexmode - 1 ) - r[ i ];
        r[ i ] = t & 0xf;
    }
    saturn.carry = 0;
}

static void inc_register( unsigned char* r, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int c = 1;

    for ( int i = s; i <= e; i++ ) {
        t = r[ i ] + c;
        if ( t < ( int )saturn.hexmode ) {
            r[ i ] = t & 0xf;
            c = 0;
            break;
        } else {
            r[ i ] = ( t - saturn.hexmode ) & 0xf;
            c = 1;
        }
    }

    saturn.carry = c ? 1 : 0;
}

static void add_register_constant( unsigned char* r, int code, int val )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int c = val;

    for ( int i = s; i <= e; i++ ) {
        t = r[ i ] + c;
        if ( t < 16 ) {
            r[ i ] = t & 0xf;
            c = 0;
            break;
        } else {
            r[ i ] = ( t - 16 ) & 0xf;
            c = 1;
        }
    }

    saturn.carry = c ? 1 : 0;
}

static void dec_register( unsigned char* r, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int c = 1;

    for ( int i = s; i <= e; i++ ) {
        t = r[ i ] - c;
        if ( t >= 0 ) {
            r[ i ] = t & 0xf;
            c = 0;
            break;
        } else {
            r[ i ] = ( t + saturn.hexmode ) & 0xf;
            c = 1;
        }
    }

    saturn.carry = c ? 1 : 0;
}

static void sub_register_constant( unsigned char* r, int code, int val )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int c = val;

    for ( int i = s; i <= e; i++ ) {
        t = r[ i ] - c;
        if ( t >= 0 ) {
            r[ i ] = t & 0xf;
            c = 0;
            break;
        } else {
            r[ i ] = ( t + 16 ) & 0xf;
            c = 1;
        }
    }

    saturn.carry = c ? 1 : 0;
}

static void zero_register( unsigned char* r, int code )
{
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ )
        r[ i ] = 0;
}

static void or_register( unsigned char* res, unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ )
        res[ i ] = ( r1[ i ] | r2[ i ] ) & 0xf;
}

static void and_register( unsigned char* res, unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ )
        res[ i ] = ( r1[ i ] & r2[ i ] ) & 0xf;
}

static void copy_register( unsigned char* to, unsigned char* from, int code )
{
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ )
        to[ i ] = from[ i ];
}

static void exchange_register( unsigned char* r1, unsigned char* r2, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ ) {
        t = r1[ i ];
        r1[ i ] = r2[ i ];
        r2[ i ] = t;
    }
}

static void exchange_reg( unsigned char* r, Address* d, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ ) {
        t = r[ i ];
        r[ i ] = ( *d >> ( i * 4 ) ) & 0x0f;
        *d &= ~nibble_masks[ i ];
        *d |= t << ( i * 4 );
    }
}

static void shift_left_register( unsigned char* r, int code )
{
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = e; i > s; i-- )
        r[ i ] = r[ i - 1 ] & 0x0f;

    r[ s ] = 0;
}

static void shift_left_circ_register( unsigned char* r, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int t = r[ e ] & 0x0f;

    for ( int i = e; i > s; i-- )
        r[ i ] = r[ i - 1 ] & 0x0f;

    r[ s ] = t;
}

static void shift_right_register( unsigned char* r, int code )
{
    int s = get_start( code );
    int e = get_end( code );

    if ( r[ s ] & 0x0f )
        saturn.st[ SB ] = 1;

    for ( int i = s; i < e; i++ )
        r[ i ] = r[ i + 1 ] & 0x0f;

    r[ e ] = 0;
}

static void shift_right_circ_register( unsigned char* r, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int t = r[ s ] & 0x0f;

    for ( int i = s; i < e; i++ )
        r[ i ] = r[ i + 1 ] & 0x0f;

    r[ e ] = t;
    if ( t )
        saturn.st[ SB ] = 1;
}

static void shift_right_bit_register( unsigned char* r, int code )
{
    int t;
    int s = get_start( code );
    int e = get_end( code );
    int sb = 0;

    for ( int i = e; i >= s; i-- ) {
        t = ( ( ( r[ i ] >> 1 ) & 7 ) | ( sb << 3 ) ) & 0x0f;
        sb = r[ i ] & 1;
        r[ i ] = t;
    }
    if ( sb )
        saturn.st[ SB ] = 1;
}

static int is_zero_register( unsigned char* r, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 1;

    for ( int i = s; i <= e; i++ )
        if ( ( r[ i ] & 0xf ) != 0 ) {
            z = 0;
            break;
        }

    return z;
}

static int is_not_zero_register( unsigned char* r, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 0;

    for ( int i = s; i <= e; i++ )
        if ( ( r[ i ] & 0xf ) != 0 ) {
            z = 1;
            break;
        }

    return z;
}

static int is_equal_register( unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 1;

    for ( int i = s; i <= e; i++ )
        if ( ( r1[ i ] & 0xf ) != ( r2[ i ] & 0xf ) ) {
            z = 0;
            break;
        }

    return z;
}

static int is_not_equal_register( unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 0;

    for ( int i = s; i <= e; i++ )
        if ( ( r1[ i ] & 0xf ) != ( r2[ i ] & 0xf ) ) {
            z = 1;
            break;
        }

    return z;
}

static int is_less_register( unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 0;

    for ( int i = e; i >= s; i-- ) {
        if ( ( int )( r1[ i ] & 0xf ) < ( int )( r2[ i ] & 0xf ) ) {
            z = 1;
            break;
        }
        if ( ( int )( r1[ i ] & 0xf ) > ( int )( r2[ i ] & 0xf ) ) {
            z = 0;
            break;
        }
    }

    return z;
}

static int is_less_or_equal_register( unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 1;

    for ( int i = e; i >= s; i-- ) {
        if ( ( int )( r1[ i ] & 0xf ) < ( int )( r2[ i ] & 0xf ) ) {
            z = 1;
            break;
        }
        if ( ( int )( r1[ i ] & 0xf ) > ( int )( r2[ i ] & 0xf ) ) {
            z = 0;
            break;
        }
    }

    return z;
}

static int is_greater_register( unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 0;

    for ( int i = e; i >= s; i-- ) {
        if ( ( int )( r1[ i ] & 0xf ) > ( int )( r2[ i ] & 0xf ) ) {
            z = 1;
            break;
        }
        if ( ( int )( r1[ i ] & 0xf ) < ( int )( r2[ i ] & 0xf ) ) {
            z = 0;
            break;
        }
    }

    return z;
}

static int is_greater_or_equal_register( unsigned char* r1, unsigned char* r2, int code )
{
    int s = get_start( code );
    int e = get_end( code );
    int z = 1;

    for ( int i = e; i >= s; i-- ) {
        if ( ( int )( r1[ i ] & 0xf ) < ( int )( r2[ i ] & 0xf ) ) {
            z = 0;
            break;
        }
        if ( ( int )( r1[ i ] & 0xf ) > ( int )( r2[ i ] & 0xf ) ) {
            z = 1;
            break;
        }
    }

    return z;
}

static void load_addr( Address* dat, Address addr, int n )
{
    for ( int i = 0; i < n; i++ ) {
        *dat &= ~nibble_masks[ i ];
        *dat |= bus_fetch_nibble( addr + i ) << ( i * 4 );
    }
}

static inline int get_program_stat( int n ) { return saturn.pstat[ n ]; }

static inline void set_register_nibble( unsigned char* reg, int n, unsigned char val ) { reg[ n ] = val; }

static inline unsigned char get_register_nibble( unsigned char* reg, int n ) { return reg[ n ]; }

static inline void set_register_bit( unsigned char* reg, int n ) { reg[ n / 4 ] |= ( 1 << ( n % 4 ) ); }

static inline void clear_register_bit( unsigned char* reg, int n ) { reg[ n / 4 ] &= ~( 1 << ( n % 4 ) ); }

static inline int get_register_bit( unsigned char* reg, int n ) { return ( ( int )( reg[ n / 4 ] & ( 1 << ( n % 4 ) ) ) > 0 ) ? 1 : 0; }


static inline void load_constant( unsigned char* reg, int n, Address addr )
{
    int p = saturn.p;

    for ( int i = 0; i < n; i++ ) {
        reg[ p ] = bus_fetch_nibble( addr + i );
        p = ( p + 1 ) & 0xf;
    }
}

static inline void register_to_address( unsigned char* reg, Address* dat, int s )
{
    int n = ( s ) ? 4 : 5;

    for ( int i = 0; i < n; i++ ) {
        *dat &= ~nibble_masks[ i ];
        *dat |= ( reg[ i ] & 0x0f ) << ( i * 4 );
    }
}

static inline long dat_to_addr( unsigned char* dat )
{
    Address addr = 0;

    for ( int i = 4; i >= 0; i-- ) {
        addr <<= 4;
        addr |= ( dat[ i ] & 0xf );
    }

    return addr;
}

static inline void addr_to_dat( Address addr, unsigned char* dat )
{
    for ( int i = 0; i < 5; i++ ) {
        dat[ i ] = ( addr & 0xf );
        addr >>= 4;
    }
}

static inline void add_address( Address* dat, int add )
{
    *dat += add;

    saturn.carry = ( *dat & ( Address )0xfff00000 ) ? 1 : 0;

    *dat &= 0xfffff;
}

static inline void store( Address dat, unsigned char* reg, int code )
{
    cyc += 8;
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ )
        bus_write_nibble( dat++, reg[ i ] );
}

static inline void store_n( Address dat, unsigned char* reg, int n )
{
    cyc += 8;
    for ( int i = 0; i < n; i++ )
        bus_write_nibble( dat++, reg[ i ] );
}

static inline void recall( unsigned char* reg, Address dat, int code )
{
    cyc += 8;
    int s = get_start( code );
    int e = get_end( code );

    for ( int i = s; i <= e; i++ )
        reg[ i ] = read_nibble_crc( dat++ );
}

static inline void recall_n( unsigned char* reg, Address dat, int n )
{
    cyc += 8;
    for ( int i = 0; i < n; i++ )
        reg[ i ] = read_nibble_crc( dat++ );
}

static bool step_instruction_00e( void )
{
    bool illegal_instruction = false;

    int op2 = bus_fetch_nibble( saturn.pc + 2 );

    switch ( bus_fetch_nibble( saturn.pc + 3 ) ) {
        case 0: /* A=A&B */
            saturn.pc += 4;
            and_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ B ], op2 );
            break;
        case 1: /* B=B&C */
            saturn.pc += 4;
            and_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ C ], op2 );
            break;
        case 2: /* C=C&A */
            saturn.pc += 4;
            and_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ A ], op2 );
            break;
        case 3: /* D=D&C */
            saturn.pc += 4;
            and_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ C ], op2 );
            break;
        case 4: /* B=B&A */
            saturn.pc += 4;
            and_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ A ], op2 );
            break;
        case 5: /* C=C&B */
            saturn.pc += 4;
            and_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ B ], op2 );
            break;
        case 6: /* A=A&C */
            saturn.pc += 4;
            and_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ C ], op2 );
            break;
        case 7: /* C=C&D */
            saturn.pc += 4;
            and_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ D ], op2 );
            break;
        case 8: /* A=A!B */
            saturn.pc += 4;
            or_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ B ], op2 );
            break;
        case 9: /* B=B!C */
            saturn.pc += 4;
            or_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ C ], op2 );
            break;
        case 0xa: /* C=C!A */
            saturn.pc += 4;
            or_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ A ], op2 );
            break;
        case 0xb: /* D=D!C */
            saturn.pc += 4;
            or_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ C ], op2 );
            break;
        case 0xc: /* B=B!A */
            saturn.pc += 4;
            or_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ A ], op2 );
            break;
        case 0xd: /* C=C!B */
            saturn.pc += 4;
            or_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ B ], op2 );
            break;
        case 0xe: /* A=A!C */
            saturn.pc += 4;
            or_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ C ], op2 );
            break;
        case 0xf: /* C=C!D */
            saturn.pc += 4;
            or_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ D ], op2 );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_00( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 1 ) ) {
        case 0: /* RTNSXM */
            saturn.st[ XM ] = 1;
            saturn.pc = pop_return_addr();
            break;
        case 1: /* RTN */
            saturn.pc = pop_return_addr();
            break;
        case 2: /* RTNSC */
            saturn.carry = 1;
            saturn.pc = pop_return_addr();
            break;
        case 3: /* RTNCC */
            saturn.carry = 0;
            saturn.pc = pop_return_addr();
            break;
        case 4: /* SETHEX */
            saturn.pc += 2;
            saturn.hexmode = HEX;
            break;
        case 5: /* SETDEC */
            saturn.pc += 2;
            saturn.hexmode = DEC;
            break;
        case 6: /* RSTK=C */
            push_return_addr( dat_to_addr( saturn.reg[ C ] ) );
            saturn.pc += 2;
            break;
        case 7: /* C=RSTK */
            saturn.pc += 2;
            addr_to_dat( pop_return_addr(), saturn.reg[ C ] );
            break;
        case 8: /* CLRST */
            saturn.pc += 2;
            for ( int i = 0; i < 12; i++ )
                saturn.pstat[ i ] = 0;
            break;
        case 9: /* C=ST */
            saturn.pc += 2;
            for ( int i = 0; i < 12; i++ )
                if ( saturn.pstat[ i ] )
                    saturn.reg[ C ][ i / 4 ] |= 1 << ( i % 4 );
                else
                    saturn.reg[ C ][ i / 4 ] &= ~( 1 << ( i % 4 ) ) & 0xf;
            break;
        case 0xa: /* ST=C */
            saturn.pc += 2;
            for ( int i = 0; i < 12; i++ )
                saturn.pstat[ i ] = ( saturn.reg[ C ][ i / 4 ] >> ( i % 4 ) ) & 1;
            break;
        case 0xb: /* CSTEX */
            saturn.pc += 2;
            {
                int tmp;

                for ( int i = 0; i < 12; i++ ) {
                    tmp = saturn.pstat[ i ];
                    saturn.pstat[ i ] = ( saturn.reg[ C ][ i / 4 ] >> ( i % 4 ) ) & 1;
                    if ( tmp )
                        saturn.reg[ C ][ i / 4 ] |= 1 << ( i % 4 );
                    else
                        saturn.reg[ C ][ i / 4 ] &= ~( 1 << ( i % 4 ) ) & 0xf;
                }
            }
            break;
        case 0xc: /* P=P+1 */
            saturn.pc += 2;
            if ( saturn.p == 0xf ) {
                saturn.p = 0;
                saturn.carry = 1;
            } else {
                saturn.p += 1;
                saturn.carry = 0;
            }
            break;
        case 0xd: /* P=P-1 */
            saturn.pc += 2;
            if ( saturn.p == 0 ) {
                saturn.p = 0xf;
                saturn.carry = 1;
            } else {
                saturn.p -= 1;
                saturn.carry = 0;
            }
            break;
        case 0xe:
            illegal_instruction = step_instruction_00e();
            break;
        case 0xf: /* RTI */
            if ( saturn.int_pending ) {
                saturn.int_pending = false;
                saturn.interruptable = false;
                saturn.pc = 0xf;
            } else {
                saturn.pc = pop_return_addr();
                saturn.interruptable = true;
            }
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_010( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* saturn.reg_r[ 0 ]=A */
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 0 ], saturn.reg[ A ], W_FIELD );
            break;
        case 1: /* saturn.reg_r[ 1 ]=A */
        case 5:
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 1 ], saturn.reg[ A ], W_FIELD );
            break;
        case 2: /* saturn.reg_r[ 2 ]=A */
        case 6:
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 2 ], saturn.reg[ A ], W_FIELD );
            break;
        case 3: /* saturn.reg_r[ 3 ]=A */
        case 7:
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 3 ], saturn.reg[ A ], W_FIELD );
            break;
        case 4: /* saturn.reg_r[ 4 ]=A */
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 4 ], saturn.reg[ A ], W_FIELD );
            break;
        case 8: /* saturn.reg_r[ 0 ]=C */
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 0 ], saturn.reg[ C ], W_FIELD );
            break;
        case 9: /* saturn.reg_r[ 1 ]=C */
        case 0xd:
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 1 ], saturn.reg[ C ], W_FIELD );
            break;
        case 0xa: /* saturn.reg_r[ 2 ]=C */
        case 0xe:
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 2 ], saturn.reg[ C ], W_FIELD );
            break;
        case 0xb: /* saturn.reg_r[ 3 ]=C */
        case 0xf:
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 3 ], saturn.reg[ C ], W_FIELD );
            break;
        case 0xc: /* saturn.reg_r[ 4 ]=C */
            saturn.pc += 3;
            copy_register( saturn.reg_r[ 4 ], saturn.reg[ C ], W_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_011( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* A=R0 */
            saturn.pc += 3;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 0 ], W_FIELD );
            break;
        case 1: /* A=R1 */
        case 5:
            saturn.pc += 3;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 1 ], W_FIELD );
            break;
        case 2: /* A=R2 */
        case 6:
            saturn.pc += 3;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 2 ], W_FIELD );
            break;
        case 3: /* A=R3 */
        case 7:
            saturn.pc += 3;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 3 ], W_FIELD );
            break;
        case 4: /* A=R4 */
            saturn.pc += 3;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 4 ], W_FIELD );
            break;
        case 8: /* C=R0 */
            saturn.pc += 3;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 0 ], W_FIELD );
            break;
        case 9: /* C=R1 */
        case 0xd:
            saturn.pc += 3;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 1 ], W_FIELD );
            break;
        case 0xa: /* C=R2 */
        case 0xe:
            saturn.pc += 3;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 2 ], W_FIELD );
            break;
        case 0xb: /* C=R3 */
        case 0xf:
            saturn.pc += 3;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 3 ], W_FIELD );
            break;
        case 0xc: /* C=R4 */
            saturn.pc += 3;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 4 ], W_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_012( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* AR0EX */
            saturn.pc += 3;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 0 ], W_FIELD );
            break;
        case 1: /* AR1EX */
        case 5:
            saturn.pc += 3;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 1 ], W_FIELD );
            break;
        case 2: /* AR2EX */
        case 6:
            saturn.pc += 3;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 2 ], W_FIELD );
            break;
        case 3: /* AR3EX */
        case 7:
            saturn.pc += 3;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 3 ], W_FIELD );
            break;
        case 4: /* AR4EX */
            saturn.pc += 3;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 4 ], W_FIELD );
            break;
        case 8: /* CR0EX */
            saturn.pc += 3;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 0 ], W_FIELD );
            break;
        case 9: /* CR1EX */
        case 0xd:
            saturn.pc += 3;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 1 ], W_FIELD );
            break;
        case 0xa: /* CR2EX */
        case 0xe:
            saturn.pc += 3;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 2 ], W_FIELD );
            break;
        case 0xb: /* CR3EX */
        case 0xf:
            saturn.pc += 3;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 3 ], W_FIELD );
            break;
        case 0xc: /* CR4EX */
            saturn.pc += 3;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 4 ], W_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_013( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* D0=A */
            saturn.pc += 3;
            register_to_address( saturn.reg[ A ], &saturn.d[0], 0 );
            break;
        case 1: /* D1=A */
            saturn.pc += 3;
            register_to_address( saturn.reg[ A ], &saturn.d[1], 0 );
            break;
        case 2: /* AD0EX */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ A ], &saturn.d[0], A_FIELD );
            break;
        case 3: /* AD1EX */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ A ], &saturn.d[1], A_FIELD );
            break;
        case 4: /* D0=C */
            saturn.pc += 3;
            register_to_address( saturn.reg[ C ], &saturn.d[0], 0 );
            break;
        case 5: /* D1=C */
            saturn.pc += 3;
            register_to_address( saturn.reg[ C ], &saturn.d[1], 0 );
            break;
        case 6: /* CD0EX */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ C ], &saturn.d[0], A_FIELD );
            break;
        case 7: /* CD1EX */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ C ], &saturn.d[1], A_FIELD );
            break;
        case 8: /* D0=AS */
            saturn.pc += 3;
            register_to_address( saturn.reg[ A ], &saturn.d[0], 1 );
            break;
        case 9: /* saturn.d[1]=AS */
            saturn.pc += 3;
            register_to_address( saturn.reg[ A ], &saturn.d[1], 1 );
            break;
        case 0xa: /* AD0XS */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ A ], &saturn.d[0], IN_FIELD );
            break;
        case 0xb: /* AD1XS */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ A ], &saturn.d[1], IN_FIELD );
            break;
        case 0xc: /* D0=CS */
            saturn.pc += 3;
            register_to_address( saturn.reg[ C ], &saturn.d[0], 1 );
            break;
        case 0xd: /* D1=CS */
            saturn.pc += 3;
            register_to_address( saturn.reg[ C ], &saturn.d[1], 1 );
            break;
        case 0xe: /* CD0XS */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ C ], &saturn.d[0], IN_FIELD );
            break;
        case 0xf: /* CD1XS */
            saturn.pc += 3;
            exchange_reg( saturn.reg[ C ], &saturn.d[1], IN_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_014( void )
{
    bool illegal_instruction = false;

    int op3 = bus_fetch_nibble( saturn.pc + 2 );
    int opX = op3 < 8 ? 0xf : 6;
    switch ( op3 & 7 ) {
        case 0: /* DAT0=A */
            saturn.pc += 3;
            store( saturn.d[0], saturn.reg[ A ], opX );
            break;
        case 1: /* DAT1=A */
            saturn.pc += 3;
            store( saturn.d[1], saturn.reg[ A ], opX );
            break;
        case 2: /* A=DAT0 */
            saturn.pc += 3;
            recall( saturn.reg[ A ], saturn.d[0], opX );
            break;
        case 3: /* A=DAT1 */
            saturn.pc += 3;
            recall( saturn.reg[ A ], saturn.d[1], opX );
            break;
        case 4: /* DAT0=C */
            saturn.pc += 3;
            store( saturn.d[0], saturn.reg[ C ], opX );
            break;
        case 5: /* DAT1=C */
            saturn.pc += 3;
            store( saturn.d[1], saturn.reg[ C ], opX );
            break;
        case 6: /* C=DAT0 */
            saturn.pc += 3;
            recall( saturn.reg[ C ], saturn.d[0], opX );
            break;
        case 7: /* C=DAT1 */
            saturn.pc += 3;
            recall( saturn.reg[ C ], saturn.d[1], opX );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_015( void )
{
    bool illegal_instruction = false;

    int op3 = bus_fetch_nibble( saturn.pc + 2 );
    int op4 = bus_fetch_nibble( saturn.pc + 3 );
    if ( op3 >= 8 ) {
        switch ( op3 & 7 ) {
            case 0: /* DAT0=A */
                saturn.pc += 4;
                store_n( saturn.d[0], saturn.reg[ A ], op4 + 1 );
                break;
            case 1: /* DAT1=A */
                saturn.pc += 4;
                store_n( saturn.d[1], saturn.reg[ A ], op4 + 1 );
                break;
            case 2: /* A=DAT0 */
                saturn.pc += 4;
                recall_n( saturn.reg[ A ], saturn.d[0], op4 + 1 );
                break;
            case 3: /* A=DAT1 */
                saturn.pc += 4;
                recall_n( saturn.reg[ A ], saturn.d[1], op4 + 1 );
                break;
            case 4: /* DAT0=C */
                saturn.pc += 4;
                store_n( saturn.d[0], saturn.reg[ C ], op4 + 1 );
                break;
            case 5: /* DAT1=C */
                saturn.pc += 4;
                store_n( saturn.d[1], saturn.reg[ C ], op4 + 1 );
                break;
            case 6: /* C=DAT0 */
                saturn.pc += 4;
                recall_n( saturn.reg[ C ], saturn.d[0], op4 + 1 );
                break;
            case 7: /* C=DAT1 */
                saturn.pc += 4;
                recall_n( saturn.reg[ C ], saturn.d[1], op4 + 1 );
                break;
            default:
                illegal_instruction = true;
        }
    } else {
        switch ( op3 ) {
            case 0: /* DAT0=A */
                saturn.pc += 4;
                store( saturn.d[0], saturn.reg[ A ], op4 );
                break;
            case 1: /* DAT1=A */
                saturn.pc += 4;
                store( saturn.d[1], saturn.reg[ A ], op4 );
                break;
            case 2: /* A=DAT0 */
                saturn.pc += 4;
                recall( saturn.reg[ A ], saturn.d[0], op4 );
                break;
            case 3: /* A=DAT1 */
                saturn.pc += 4;
                recall( saturn.reg[ A ], saturn.d[1], op4 );
                break;
            case 4: /* DAT0=C */
                saturn.pc += 4;
                store( saturn.d[0], saturn.reg[ C ], op4 );
                break;
            case 5: /* DAT1=C */
                saturn.pc += 4;
                store( saturn.d[1], saturn.reg[ C ], op4 );
                break;
            case 6: /* C=DAT0 */
                saturn.pc += 4;
                recall( saturn.reg[ C ], saturn.d[0], op4 );
                break;
            case 7: /* C=DAT1 */
                saturn.pc += 4;
                recall( saturn.reg[ C ], saturn.d[1], op4 );
                break;
            default:
                illegal_instruction = true;
        }
    }

    return illegal_instruction;
}

static bool step_instruction_01( void )
{
    bool illegal_instruction = false;
    int op3;

    switch ( bus_fetch_nibble( saturn.pc + 1 ) ) {
        case 0:
            illegal_instruction = step_instruction_010();
            break;
        case 1:
            illegal_instruction = step_instruction_011();
            break;
        case 2:
            illegal_instruction = step_instruction_012();
            break;
        case 3:
            illegal_instruction = step_instruction_013();
            break;
        case 4:
            illegal_instruction = step_instruction_014();
            break;
        case 5:
            illegal_instruction = step_instruction_015();
            break;
        case 6:
            op3 = bus_fetch_nibble( saturn.pc + 2 );
            saturn.pc += 3;
            add_address( &saturn.d[0], op3 + 1 );
            break;
        case 7:
            op3 = bus_fetch_nibble( saturn.pc + 2 );
            saturn.pc += 3;
            add_address( &saturn.d[1], op3 + 1 );
            break;
        case 8:
            op3 = bus_fetch_nibble( saturn.pc + 2 );
            saturn.pc += 3;
            add_address( &saturn.d[0], -( op3 + 1 ) );
            break;
        case 9:
            load_addr( &saturn.d[0], saturn.pc + 2, 2 );
            saturn.pc += 4;
            break;
        case 0xa:
            load_addr( &saturn.d[0], saturn.pc + 2, 4 );
            saturn.pc += 6;
            break;
        case 0xb:
            load_addr( &saturn.d[0], saturn.pc + 2, 5 );
            saturn.pc += 7;
            break;
        case 0xc:
            op3 = bus_fetch_nibble( saturn.pc + 2 );
            saturn.pc += 3;
            add_address( &saturn.d[1], -( op3 + 1 ) );
            break;
        case 0xd:
            load_addr( &saturn.d[1], saturn.pc + 2, 2 );
            saturn.pc += 4;
            break;
        case 0xe:
            load_addr( &saturn.d[1], saturn.pc + 2, 4 );
            saturn.pc += 6;
            break;
        case 0xf:
            load_addr( &saturn.d[1], saturn.pc + 2, 5 );
            saturn.pc += 7;
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_02( void )
{
    bool illegal_instruction = false;

    int op2 = bus_fetch_nibble( saturn.pc + 1 );
    saturn.pc += 2;
    saturn.p = op2;

    return illegal_instruction;
}

static bool step_instruction_03( void )
{
    bool illegal_instruction = false;

    int op2 = bus_fetch_nibble( saturn.pc + 1 );
    load_constant( saturn.reg[ C ], op2 + 1, saturn.pc + 2 );
    saturn.pc += 3 + op2;

    return illegal_instruction;
}

static bool step_instruction_04( void )
{
    bool illegal_instruction = false;

    int op2 = read_nibbles( saturn.pc + 1, 2 );
    if ( op2 == 0x02 ) {
        saturn.pc += 3;
    } else {
        if ( saturn.carry != 0 ) {
            if ( op2 ) {
                if ( op2 & 0x80 )
                    op2 |= jumpmasks[ 2 ];
                saturn.pc = ( saturn.pc + op2 + 1 ) & 0xfffff;
            } else
                saturn.pc = pop_return_addr();
        } else
            saturn.pc += 3;
    }

    return illegal_instruction;
}

static bool step_instruction_05( void )
{
    bool illegal_instruction = false;

    if ( saturn.carry == 0 ) {
        int op2 = read_nibbles( saturn.pc + 1, 2 );
        if ( op2 ) {
            if ( op2 & 0x80 )
                op2 |= jumpmasks[ 2 ];
            saturn.pc = ( saturn.pc + op2 + 1 ) & 0xfffff;
        } else
            saturn.pc = pop_return_addr();
    } else
        saturn.pc += 3;

    return illegal_instruction;
}

static bool step_instruction_06( void )
{
    bool illegal_instruction = false;

    int op2 = read_nibbles( saturn.pc + 1, 3 );
    if ( op2 == 0x003 )
        saturn.pc += 4;
    else {
        if ( op2 == 0x004 ) {
            int op3 = read_nibbles( saturn.pc + 4, 1 );
            saturn.pc += 5;
            if ( op3 != 0 ) {
                
                illegal_instruction = true;
                return illegal_instruction;
            }
        } else {
            if ( op2 & 0x800 )
                op2 |= jumpmasks[ 3 ];
            saturn.pc = ( op2 + saturn.pc + 1 ) & 0xfffff;
        }
    }

    return illegal_instruction;
}

static bool step_instruction_07( void )
{
    bool illegal_instruction = false;

    int op2 = read_nibbles( saturn.pc + 1, 3 );
    if ( op2 & 0x800 )
        op2 |= jumpmasks[ 3 ];
    push_return_addr( saturn.pc + 4 );
    saturn.pc = ( op2 + saturn.pc + 4 ) & 0xfffff;

    return illegal_instruction;
}

static bool step_instruction_08a( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* ?A=B */
            saturn.carry = is_equal_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 1: /* ?B=C */
            saturn.carry = is_equal_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 2: /* ?A=C */
            saturn.carry = is_equal_register( saturn.reg[ A ], saturn.reg[ C ], A_FIELD );
            break;
        case 3: /* ?C=D */
            saturn.carry = is_equal_register( saturn.reg[ C ], saturn.reg[ D ], A_FIELD );
            break;
        case 4: /* ?A#B */
            saturn.carry = is_not_equal_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 5: /* ?B#C */
            saturn.carry = is_not_equal_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 6: /* ?A#C */
            saturn.carry = is_not_equal_register( saturn.reg[ A ], saturn.reg[ C ], A_FIELD );
            break;
        case 7: /* ?C#D */
            saturn.carry = is_not_equal_register( saturn.reg[ C ], saturn.reg[ D ], A_FIELD );
            break;
        case 8: /* ?A=0 */
            saturn.carry = is_zero_register( saturn.reg[ A ], A_FIELD );
            break;
        case 9: /* ?B=0 */
            saturn.carry = is_zero_register( saturn.reg[ B ], A_FIELD );
            break;
        case 0xa: /* ?C=0 */
            saturn.carry = is_zero_register( saturn.reg[ C ], A_FIELD );
            break;
        case 0xb: /* ?D=0 */
            saturn.carry = is_zero_register( saturn.reg[ D ], A_FIELD );
            break;
        case 0xc: /* ?A#0 */
            saturn.carry = is_not_zero_register( saturn.reg[ A ], A_FIELD );
            break;
        case 0xd: /* ?B#0 */
            saturn.carry = is_not_zero_register( saturn.reg[ B ], A_FIELD );
            break;
        case 0xe: /* ?C#0 */
            saturn.carry = is_not_zero_register( saturn.reg[ C ], A_FIELD );
            break;
        case 0xf: /* ?D#0 */
            saturn.carry = is_not_zero_register( saturn.reg[ D ], A_FIELD );
            break;
        default:
            illegal_instruction = true;
    }
    if ( saturn.carry ) {
        saturn.pc += 3;

        int op3 = read_nibbles( saturn.pc, 2 );

        if ( op3 ) {
            if ( op3 & 0x80 )
                op3 |= jumpmasks[ 2 ];
            saturn.pc = ( saturn.pc + op3 ) & 0xfffff;
        } else
            saturn.pc = pop_return_addr();
    } else
        saturn.pc += 5;

    return illegal_instruction;
}

static bool step_instruction_0808( void )
{
    bool illegal_instruction = false;

    int op4 = bus_fetch_nibble( saturn.pc + 3 );
    int op5;

    switch ( op4 ) {
        case 0: /* INTON */
            saturn.pc += 4;
            saturn.kbd_ien = true;
            break;
        case 1: /* RSI... */
            op5 = bus_fetch_nibble( saturn.pc + 4 );
            saturn.pc += 5;
            {
                saturn.kbd_ien = true;
                int gen_intr = 0;
                for ( int i = 0; i < KEYS_BUFFER_SIZE; i++ ) {
                    if ( keybuf[ i ] != 0 ) {
                        gen_intr = 1;
                        break;
                    }
                }
                if ( gen_intr )
                    do_kbd_int();
            }
            break;
        case 2: /* LA... */
            op5 = bus_fetch_nibble( saturn.pc + 4 );
            load_constant( saturn.reg[ A ], op5 + 1, saturn.pc + 5 );
            saturn.pc += 6 + op5;
            break;
        case 3: /* BUSCB */
            saturn.pc += 4;
            break;
        case 4: /* ABIT=0 */
            op5 = bus_fetch_nibble( saturn.pc + 4 );
            saturn.pc += 5;
            clear_register_bit( saturn.reg[ A ], op5 );
            break;
        case 5: /* ABIT=1 */
            op5 = bus_fetch_nibble( saturn.pc + 4 );
            saturn.pc += 5;
            set_register_bit( saturn.reg[ A ], op5 );
            break;
        case 8: /* CBIT=0 */
            op5 = bus_fetch_nibble( saturn.pc + 4 );
            saturn.pc += 5;
            clear_register_bit( saturn.reg[ C ], op5 );
            break;
        case 9: /* CBIT=1 */
            op5 = bus_fetch_nibble( saturn.pc + 4 );
            saturn.pc += 5;
            set_register_bit( saturn.reg[ C ], op5 );
            break;
        case 6:   /* ?ABIT=0 */
        case 7:   /* ?ABIT=1 */
        case 0xa: /* ?CBIT=0 */
        case 0xb: /* ?CBIT=1 */
            op5 = bus_fetch_nibble( saturn.pc + 4 );
            saturn.carry = ( get_register_bit( ( op4 < 8 ) ? saturn.reg[ A ] : saturn.reg[ C ], op5 ) == ( ( op4 == 6 || op4 == 0xa ) ? 0 : 1 ) ) ? 1 : 0;
            if ( saturn.carry ) {
                saturn.pc += 5;
                int op6 = read_nibbles( saturn.pc, 2 );
                if ( op6 ) {
                    if ( op6 & 0x80 )
                        op6 |= jumpmasks[ 2 ];
                    saturn.pc = ( saturn.pc + op6 ) & 0xfffff;
                } else
                    saturn.pc = pop_return_addr();
            } else
                saturn.pc += 7;
            break;
        case 0xc: /* PC=(A) */
            saturn.pc = read_nibbles( dat_to_addr( saturn.reg[ A ] ), 5 );
            break;
        case 0xd: /* BUSCD */
            saturn.pc += 4;
            break;
        case 0xe: /* PC=(C) */
            saturn.pc = read_nibbles( dat_to_addr( saturn.reg[ C ] ), 5 );
            break;
        case 0xf: /* INTOFF */
            saturn.pc += 4;
            saturn.kbd_ien = false;
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_080( void )
{
    bool illegal_instruction = false;

    int op4;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* OUT=CS */
            saturn.pc += 3;
            copy_register( saturn.out, saturn.reg[ C ], OUTS_FIELD );
            break;
        case 1: /* OUT=C */
            saturn.pc += 3;
            copy_register( saturn.out, saturn.reg[ C ], OUT_FIELD );
            break;
        case 2: /* A=IN */
            saturn.pc += 3;
            do_in();
            copy_register( saturn.reg[ A ], saturn.in, IN_FIELD );
            break;
        case 3: /* C=IN */
            saturn.pc += 3;
            do_in();
            copy_register( saturn.reg[ C ], saturn.in, IN_FIELD );
            break;
        case 4: /* UNCNFG */
            saturn.pc += 3;
            {
                int i;
                unsigned int conf = 0;

                for ( i = 4; i >= 0; i-- ) {
                    conf <<= 4;
                    conf |= saturn.reg[ C ][ i ];
                }

                for ( i = 0; i < 6; i++ ) {
                    if ( saturn.mem_cntl[ i ].config[ 0 ] == conf ) {
                        saturn.mem_cntl[ i ].unconfigured = conf_tab[ i ];

                        saturn.mem_cntl[ i ].config[ 0 ] = 0x0;
                        saturn.mem_cntl[ i ].config[ 1 ] = 0x0;
                        remap();
                        break;
                    }
                }
            }
            break;
        case 5: /* CONFIG */
            saturn.pc += 3;
            {
                int i;
                unsigned long conf = 0;

                for ( i = 4; i >= 0; i-- ) {
                    conf <<= 4;
                    conf |= saturn.reg[ C ][ i ];
                }

                for ( i = 0; i < 6; i++ ) {
                    if ( saturn.mem_cntl[ i ].unconfigured ) {
                        saturn.mem_cntl[ i ].unconfigured--;
                        saturn.mem_cntl[ i ].config[ saturn.mem_cntl[ i ].unconfigured ] = conf;
                        remap();
                        break;
                    }
                }
            }
            break;
        case 6: /* C=ID */
            saturn.pc += 3;
            {
                int i;
                static int chip_id[] = { 0, 0, 0, 0, 0x05, 0xf6, 0x07, 0xf8, 0x01, 0xf2, 0, 0 };

                for ( i = 0; i < 6; i++ )
                    if ( saturn.mem_cntl[ i ].unconfigured )
                        break;

                int id = ( i < 6 ) ? chip_id[ 2 * i + ( 2 - saturn.mem_cntl[ i ].unconfigured ) ] : 0;

                for ( i = 0; i < 3; i++ ) {
                    saturn.reg[ C ][ i ] = id & 0x0f;
                    id >>= 4;
                }
            }
            break;
        case 7: /* SHUTDN */
            saturn.pc += 3;
            enter_shutdown();
            break;
        case 8:
            illegal_instruction = step_instruction_0808();
            break;
        case 9: /* C+P+1 */
            saturn.pc += 3;
            add_p_plus_one( saturn.reg[ C ] );
            break;
        case 0xa: /* RESET */
            saturn.pc += 3;
            for ( int i = 0; i < 6; i++ ) {
                saturn.mem_cntl[ i ].unconfigured = conf_tab[ i ];

                saturn.mem_cntl[ i ].config[ 0 ] = 0x0;
                saturn.mem_cntl[ i ].config[ 1 ] = 0x0;
            }
            remap();
            break;
        case 0xb: /* BUSCC */
            saturn.pc += 3;
            break;
        case 0xc: /* C=P n */
            op4 = bus_fetch_nibble( saturn.pc + 3 );
            saturn.pc += 4;
            set_register_nibble( saturn.reg[ C ], op4, saturn.p );
            break;
        case 0xd: /* P=C n */
            op4 = bus_fetch_nibble( saturn.pc + 3 );
            saturn.pc += 4;
            saturn.p = get_register_nibble( saturn.reg[ C ], op4 );
            break;
        case 0xe: /* SREQ? */
            saturn.pc += 3;
            saturn.reg[ C ][ 0 ] = 0;
            saturn.st[ SR ] = 0;
            break;
        case 0xf: /* CPEX n */
            op4 = bus_fetch_nibble( saturn.pc + 3 );
            saturn.pc += 4;
            {
                int tmp = get_register_nibble( saturn.reg[ C ], op4 );
                set_register_nibble( saturn.reg[ C ], op4, saturn.p );
                saturn.p = tmp;
            }
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_0818( void )
{
    bool illegal_instruction = false;

    int op3 = bus_fetch_nibble( saturn.pc + 3 );
    int op5 = bus_fetch_nibble( saturn.pc + 5 );

    int op4 = bus_fetch_nibble( saturn.pc + 4 );
    if ( op4 < 8 ) { /* PLUS */
        switch ( op4 & 3 ) {
            case 0: /* A=A+CON */
                saturn.pc += 6;
                add_register_constant( saturn.reg[ A ], op3, op5 + 1 );
                break;
            case 1: /* B=B+CON */
                saturn.pc += 6;
                add_register_constant( saturn.reg[ B ], op3, op5 + 1 );
                break;
            case 2: /* C=C+CON */
                saturn.pc += 6;
                add_register_constant( saturn.reg[ C ], op3, op5 + 1 );
                break;
            case 3: /* D=D+CON */
                saturn.pc += 6;
                add_register_constant( saturn.reg[ D ], op3, op5 + 1 );
                break;
            default:
                illegal_instruction = true;
        }
    } else { /* MINUS */
        switch ( op4 & 3 ) {
            case 0: /* A=A-CON */
                saturn.pc += 6;
                sub_register_constant( saturn.reg[ A ], op3, op5 + 1 );
                break;
            case 1: /* B=B-CON */
                saturn.pc += 6;
                sub_register_constant( saturn.reg[ B ], op3, op5 + 1 );
                break;
            case 2: /* C=C-CON */
                saturn.pc += 6;
                sub_register_constant( saturn.reg[ C ], op3, op5 + 1 );
                break;
            case 3: /* D=D-CON */
                saturn.pc += 6;
                sub_register_constant( saturn.reg[ D ], op3, op5 + 1 );
                break;
            default:
                illegal_instruction = true;
        }
    }

    return illegal_instruction;
}

static bool step_instruction_0819( void )
{
    bool illegal_instruction = false;

    int op3 = bus_fetch_nibble( saturn.pc + 3 );
    int op4 = bus_fetch_nibble( saturn.pc + 4 );
    switch ( op4 & 3 ) {
        case 0:
            saturn.pc += 5;
            shift_right_bit_register( saturn.reg[ A ], op3 );
            break;
        case 1:
            saturn.pc += 5;
            shift_right_bit_register( saturn.reg[ B ], op3 );
            break;
        case 2:
            saturn.pc += 5;
            shift_right_bit_register( saturn.reg[ C ], op3 );
            break;
        case 3:
            saturn.pc += 5;
            shift_right_bit_register( saturn.reg[ D ], op3 );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_081a0( void )
{
    bool illegal_instruction = false;
    int op3 = bus_fetch_nibble( saturn.pc + 3 );

    switch ( bus_fetch_nibble( saturn.pc + 5 ) ) {
        case 0: /* saturn.reg_r[ 0 ]=A */
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 0 ], saturn.reg[ A ], op3 );
            break;
        case 1: /* saturn.reg_r[ 1 ]=A */
        case 5:
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 1 ], saturn.reg[ A ], op3 );
            break;
        case 2: /* saturn.reg_r[ 2 ]=A */
        case 6:
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 2 ], saturn.reg[ A ], op3 );
            break;
        case 3: /* saturn.reg_r[ 3 ]=A */
        case 7:
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 3 ], saturn.reg[ A ], op3 );
            break;
        case 4: /* saturn.reg_r[ 4 ]=A */
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 4 ], saturn.reg[ A ], op3 );
            break;
        case 8: /* saturn.reg_r[ 0 ]=C */
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 0 ], saturn.reg[ C ], op3 );
            break;
        case 9: /* saturn.reg_r[ 1 ]=C */
        case 0xd:
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 1 ], saturn.reg[ C ], op3 );
            break;
        case 0xa: /* saturn.reg_r[ 2 ]=C */
        case 0xe:
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 2 ], saturn.reg[ C ], op3 );
            break;
        case 0xb: /* saturn.reg_r[ 3 ]=C */
        case 0xf:
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 3 ], saturn.reg[ C ], op3 );
            break;
        case 0xc: /* saturn.reg_r[ 4 ]=C */
            saturn.pc += 6;
            copy_register( saturn.reg_r[ 4 ], saturn.reg[ C ], op3 );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_081a1( void )
{
    bool illegal_instruction = false;
    int op3 = bus_fetch_nibble( saturn.pc + 3 );

    switch ( bus_fetch_nibble( saturn.pc + 5 ) ) {
        case 0: /* A=R0 */
            saturn.pc += 6;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 0 ], op3 );
            break;
        case 1: /* A=R1 */
        case 5:
            saturn.pc += 6;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 1 ], op3 );
            break;
        case 2: /* A=R2 */
        case 6:
            saturn.pc += 6;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 2 ], op3 );
            break;
        case 3: /* A=R3 */
        case 7:
            saturn.pc += 6;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 3 ], op3 );
            break;
        case 4: /* A=R4 */
            saturn.pc += 6;
            copy_register( saturn.reg[ A ], saturn.reg_r[ 4 ], op3 );
            break;
        case 8: /* C=R0 */
            saturn.pc += 6;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 0 ], op3 );
            break;
        case 9: /* C=R1 */
        case 0xd:
            saturn.pc += 6;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 1 ], op3 );
            break;
        case 0xa: /* C=R2 */
        case 0xe:
            saturn.pc += 6;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 2 ], op3 );
            break;
        case 0xb: /* C=R3 */
        case 0xf:
            saturn.pc += 6;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 3 ], op3 );
            break;
        case 0xc: /* C=R4 */
            saturn.pc += 6;
            copy_register( saturn.reg[ C ], saturn.reg_r[ 4 ], op3 );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_081a2( void )
{
    bool illegal_instruction = false;
    int op3 = bus_fetch_nibble( saturn.pc + 3 );

    switch ( bus_fetch_nibble( saturn.pc + 5 ) ) {
        case 0: /* AR0EX */
            saturn.pc += 6;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 0 ], op3 );
            break;
        case 1: /* AR1EX */
        case 5:
            saturn.pc += 6;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 1 ], op3 );
            break;
        case 2: /* AR2EX */
        case 6:
            saturn.pc += 6;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 2 ], op3 );
            break;
        case 3: /* AR3EX */
        case 7:
            saturn.pc += 6;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 3 ], op3 );
            break;
        case 4: /* AR4EX */
            saturn.pc += 6;
            exchange_register( saturn.reg[ A ], saturn.reg_r[ 4 ], op3 );
            break;
        case 8: /* CR0EX */
            saturn.pc += 6;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 0 ], op3 );
            break;
        case 9: /* CR1EX */
        case 0xd:
            saturn.pc += 6;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 1 ], op3 );
            break;
        case 0xa: /* CR2EX */
        case 0xe:
            saturn.pc += 6;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 2 ], op3 );
            break;
        case 0xb: /* CR3EX */
        case 0xf:
            saturn.pc += 6;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 3 ], op3 );
            break;
        case 0xc: /* CR4EX */
            saturn.pc += 6;
            exchange_register( saturn.reg[ C ], saturn.reg_r[ 4 ], op3 );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_081a( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 4 ) ) {
        case 0:
            illegal_instruction = step_instruction_081a0();
            break;
        case 1:
            illegal_instruction = step_instruction_081a1();
            break;
        case 2:
            illegal_instruction = step_instruction_081a2();
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_081b( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 3 ) ) {
        case 2: /* PC=A */
            saturn.pc = dat_to_addr( saturn.reg[ A ] );
            break;
        case 3: /* PC=C */
            saturn.pc = dat_to_addr( saturn.reg[ C ] );
            break;
        case 4: /* A=PC */
            saturn.pc += 4;
            addr_to_dat( saturn.pc, saturn.reg[ A ] );
            break;
        case 5: /* C=PC */
            saturn.pc += 4;
            addr_to_dat( saturn.pc, saturn.reg[ C ] );
            break;
        case 6: /* APCEX */
            saturn.pc += 4;
            {
                Address t = dat_to_addr( saturn.reg[ A ] );
                addr_to_dat( saturn.pc, saturn.reg[ A ] );
                saturn.pc = t;
            }
            break;
        case 7: /* CPCEX */
            saturn.pc += 4;
            {
                Address t = dat_to_addr( saturn.reg[ C ] );
                addr_to_dat( saturn.pc, saturn.reg[ C ] );
                saturn.pc = t;
            }
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_081( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* ASLC */
            saturn.pc += 3;
            shift_left_circ_register( saturn.reg[ A ], W_FIELD );
            break;
        case 1: /* BSLC */
            saturn.pc += 3;
            shift_left_circ_register( saturn.reg[ B ], W_FIELD );
            break;
        case 2: /* CSLC */
            saturn.pc += 3;
            shift_left_circ_register( saturn.reg[ C ], W_FIELD );
            break;
        case 3: /* DSLC */
            saturn.pc += 3;
            shift_left_circ_register( saturn.reg[ D ], W_FIELD );
            break;
        case 4: /* ASRC */
            saturn.pc += 3;
            shift_right_circ_register( saturn.reg[ A ], W_FIELD );
            break;
        case 5: /* BSRC */
            saturn.pc += 3;
            shift_right_circ_register( saturn.reg[ B ], W_FIELD );
            break;
        case 6: /* CSRC */
            saturn.pc += 3;
            shift_right_circ_register( saturn.reg[ C ], W_FIELD );
            break;
        case 7: /* DSRC */
            saturn.pc += 3;
            shift_right_circ_register( saturn.reg[ D ], W_FIELD );
            break;
        case 8: /* R = R +/- CON */
            illegal_instruction = step_instruction_0818();
            break;
        case 9: /* R SRB FIELD */
            illegal_instruction = step_instruction_0819();
            break;
        case 0xa: /* R = R FIELD, etc. */
            illegal_instruction = step_instruction_081a();
            break;
        case 0xb:
            illegal_instruction = step_instruction_081b();
            break;
        case 0xc: /* ASRB */
            saturn.pc += 3;
            shift_right_bit_register( saturn.reg[ A ], W_FIELD );
            break;
        case 0xd: /* BSRB */
            saturn.pc += 3;
            shift_right_bit_register( saturn.reg[ B ], W_FIELD );
            break;
        case 0xe: /* CSRB */
            saturn.pc += 3;
            shift_right_bit_register( saturn.reg[ C ], W_FIELD );
            break;
        case 0xf: /* DSRB */
            saturn.pc += 3;
            shift_right_bit_register( saturn.reg[ D ], W_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_08b( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 2 ) ) {
        case 0: /* ?A>B */
            saturn.carry = is_greater_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 1: /* ?B>C */
            saturn.carry = is_greater_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 2: /* ?C>A */
            saturn.carry = is_greater_register( saturn.reg[ C ], saturn.reg[ A ], A_FIELD );
            break;
        case 3: /* ?D>C */
            saturn.carry = is_greater_register( saturn.reg[ D ], saturn.reg[ C ], A_FIELD );
            break;
        case 4: /* ?A<B */
            saturn.carry = is_less_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 5: /* ?B<C */
            saturn.carry = is_less_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 6: /* ?C<A */
            saturn.carry = is_less_register( saturn.reg[ C ], saturn.reg[ A ], A_FIELD );
            break;
        case 7: /* ?D<C */
            saturn.carry = is_less_register( saturn.reg[ D ], saturn.reg[ C ], A_FIELD );
            break;
        case 8: /* ?A>=B */
            saturn.carry = is_greater_or_equal_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 9: /* ?B>=C */
            saturn.carry = is_greater_or_equal_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xa: /* ?C>=A */
            saturn.carry = is_greater_or_equal_register( saturn.reg[ C ], saturn.reg[ A ], A_FIELD );
            break;
        case 0xb: /* ?D>=C */
            saturn.carry = is_greater_or_equal_register( saturn.reg[ D ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xc: /* ?A<=B */
            saturn.carry = is_less_or_equal_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 0xd: /* ?B<=C */
            saturn.carry = is_less_or_equal_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xe: /* ?C<=A */
            saturn.carry = is_less_or_equal_register( saturn.reg[ C ], saturn.reg[ A ], A_FIELD );
            break;
        case 0xf: /* ?D<=C */
            saturn.carry = is_less_or_equal_register( saturn.reg[ D ], saturn.reg[ C ], A_FIELD );
            break;
        default:
            illegal_instruction = true;
    }
    if ( saturn.carry ) {
        saturn.pc += 3;

        int op3 = read_nibbles( saturn.pc, 2 );

        if ( op3 ) {
            if ( op3 & 0x80 )
                op3 |= jumpmasks[ 2 ];
            saturn.pc = ( saturn.pc + op3 ) & 0xfffff;
        } else
            saturn.pc = pop_return_addr();
    } else
        saturn.pc += 5;

    return illegal_instruction;
}

static bool step_instruction_08( void )
{
    bool illegal_instruction = false;
    int op1 = bus_fetch_nibble( saturn.pc + 1 );
    int op2, op3;

    switch ( op1 ) {
        case 0:
            illegal_instruction = step_instruction_080();
            break;
        case 1:
            illegal_instruction = step_instruction_081();
            break;
        case 2:
            op2 = bus_fetch_nibble( saturn.pc + 2 );
            saturn.pc += 3;
            if ( op2 & 1 )
                saturn.st[ XM ] = 0;
            if ( op2 & 2 )
                saturn.st[ SB ] = 0;
            if ( op2 & 4 )
                saturn.st[ SR ] = 0;
            if ( op2 & 8 )
                saturn.st[ MP ] = 0;
            break;
        case 3:
            op2 = bus_fetch_nibble( saturn.pc + 2 );
            saturn.carry = 1;
            if ( op2 & 1 )
                if ( saturn.st[ XM ] != 0 )
                    saturn.carry = 0;
            if ( op2 & 2 )
                if ( saturn.st[ SB ] != 0 )
                    saturn.carry = 0;
            if ( op2 & 4 )
                if ( saturn.st[ SR ] != 0 )
                    saturn.carry = 0;
            if ( op2 & 8 )
                if ( saturn.st[ MP ] != 0 )
                    saturn.carry = 0;

            if ( saturn.carry ) {
                saturn.pc += 3;
                op3 = read_nibbles( saturn.pc, 2 );
                if ( op3 ) {
                    if ( op3 & 0x80 )
                        op3 |= jumpmasks[ 2 ];
                    saturn.pc = ( saturn.pc + op3 ) & 0xfffff;
                } else
                    saturn.pc = pop_return_addr();
            } else
                saturn.pc += 5;
            break;
        case 4:
        case 5:
            op2 = bus_fetch_nibble( saturn.pc + 2 );
            saturn.pc += 3;
            saturn.pstat[ op2 ] = ( op1 == 4 ) ? 0 : 1;
            break;
        case 6:
        case 7:
            op2 = bus_fetch_nibble( saturn.pc + 2 );
            if ( op1 == 6 )
                saturn.carry = ( get_program_stat( op2 ) == 0 ) ? 1 : 0;
            else
                saturn.carry = ( get_program_stat( op2 ) != 0 ) ? 1 : 0;
            if ( saturn.carry ) {
                saturn.pc += 3;
                op3 = read_nibbles( saturn.pc, 2 );
                if ( op3 ) {
                    if ( op3 & 0x80 )
                        op3 |= jumpmasks[ 2 ];
                    saturn.pc = ( saturn.pc + op3 ) & 0xfffff;
                } else
                    saturn.pc = pop_return_addr();
            } else
                saturn.pc += 5;
            break;
        case 8:
        case 9:
            op2 = bus_fetch_nibble( saturn.pc + 2 );
            if ( op1 == 8 )
                saturn.carry = ( saturn.p != op2 ) ? 1 : 0;
            else
                saturn.carry = ( saturn.p == op2 ) ? 1 : 0;
            if ( saturn.carry ) {
                saturn.pc += 3;
                op3 = read_nibbles( saturn.pc, 2 );
                if ( op3 ) {
                    if ( op3 & 0x80 )
                        op3 |= jumpmasks[ 2 ];
                    saturn.pc = ( saturn.pc + op3 ) & 0xfffff;
                } else
                    saturn.pc = pop_return_addr();
            } else
                saturn.pc += 5;
            break;
        case 0xa:
            illegal_instruction = step_instruction_08a();
            break;
        case 0xb:
            illegal_instruction = step_instruction_08b();
            break;
        case 0xc:
            op2 = read_nibbles( saturn.pc + 2, 4 );
            if ( op2 & 0x8000 )
                op2 |= jumpmasks[ 4 ];
            saturn.pc = ( saturn.pc + op2 + 2 ) & 0xfffff;
            break;
        case 0xd:
            op2 = read_nibbles( saturn.pc + 2, 5 );
            saturn.pc = op2;
            break;
        case 0xe:
            op2 = read_nibbles( saturn.pc + 2, 4 );
            if ( op2 & 0x8000 )
                op2 |= jumpmasks[ 4 ];
            push_return_addr( saturn.pc + 6 );
            saturn.pc = ( saturn.pc + op2 + 6 ) & 0xfffff;
            break;
        case 0xf:
            op2 = read_nibbles( saturn.pc + 2, 5 );
            push_return_addr( saturn.pc + 7 );
            saturn.pc = op2;
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_09( void )
{
    bool illegal_instruction = false;
    int op1 = bus_fetch_nibble( saturn.pc + 1 );
    int op2 = bus_fetch_nibble( saturn.pc + 2 );

    if ( op1 < 8 ) {
        switch ( op2 ) {
            case 0: /* ?A=B */
                saturn.carry = is_equal_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 1: /* ?B=C */
                saturn.carry = is_equal_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 2: /* ?A=C */
                saturn.carry = is_equal_register( saturn.reg[ A ], saturn.reg[ C ], op1 );
                break;
            case 3: /* ?C=D */
                saturn.carry = is_equal_register( saturn.reg[ C ], saturn.reg[ D ], op1 );
                break;
            case 4: /* ?A#B */
                saturn.carry = is_not_equal_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 5: /* ?B#C */
                saturn.carry = is_not_equal_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 6: /* ?A#C */
                saturn.carry = is_not_equal_register( saturn.reg[ A ], saturn.reg[ C ], op1 );
                break;
            case 7: /* ?C#D */
                saturn.carry = is_not_equal_register( saturn.reg[ C ], saturn.reg[ D ], op1 );
                break;
            case 8: /* ?A=0 */
                saturn.carry = is_zero_register( saturn.reg[ A ], op1 );
                break;
            case 9: /* ?B=0 */
                saturn.carry = is_zero_register( saturn.reg[ B ], op1 );
                break;
            case 0xa: /* ?C=0 */
                saturn.carry = is_zero_register( saturn.reg[ C ], op1 );
                break;
            case 0xb: /* ?D=0 */
                saturn.carry = is_zero_register( saturn.reg[ D ], op1 );
                break;
            case 0xc: /* ?A#0 */
                saturn.carry = is_not_zero_register( saturn.reg[ A ], op1 );
                break;
            case 0xd: /* ?B#0 */
                saturn.carry = is_not_zero_register( saturn.reg[ B ], op1 );
                break;
            case 0xe: /* ?C#0 */
                saturn.carry = is_not_zero_register( saturn.reg[ C ], op1 );
                break;
            case 0xf: /* ?D#0 */
                saturn.carry = is_not_zero_register( saturn.reg[ D ], op1 );
                break;
            default:
                illegal_instruction = true;
        }
    } else {
        op1 &= 7;
        switch ( op2 ) {
            case 0: /* ?A>B */
                saturn.carry = is_greater_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 1: /* ?B>C */
                saturn.carry = is_greater_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 2: /* ?C>A */
                saturn.carry = is_greater_register( saturn.reg[ C ], saturn.reg[ A ], op1 );
                break;
            case 3: /* ?D>C */
                saturn.carry = is_greater_register( saturn.reg[ D ], saturn.reg[ C ], op1 );
                break;
            case 4: /* ?A<B */
                saturn.carry = is_less_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 5: /* ?B<C */
                saturn.carry = is_less_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 6: /* ?C<A */
                saturn.carry = is_less_register( saturn.reg[ C ], saturn.reg[ A ], op1 );
                break;
            case 7: /* ?D<C */
                saturn.carry = is_less_register( saturn.reg[ D ], saturn.reg[ C ], op1 );
                break;
            case 8: /* ?A>=B */
                saturn.carry = is_greater_or_equal_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 9: /* ?B>=C */
                saturn.carry = is_greater_or_equal_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 0xa: /* ?C>=A */
                saturn.carry = is_greater_or_equal_register( saturn.reg[ C ], saturn.reg[ A ], op1 );
                break;
            case 0xb: /* ?D>=C */
                saturn.carry = is_greater_or_equal_register( saturn.reg[ D ], saturn.reg[ C ], op1 );
                break;
            case 0xc: /* ?A<=B */
                saturn.carry = is_less_or_equal_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 0xd: /* ?B<=C */
                saturn.carry = is_less_or_equal_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 0xe: /* ?C<=A */
                saturn.carry = is_less_or_equal_register( saturn.reg[ C ], saturn.reg[ A ], op1 );
                break;
            case 0xf: /* ?D<=C */
                saturn.carry = is_less_or_equal_register( saturn.reg[ D ], saturn.reg[ C ], op1 );
                break;
            default:
                illegal_instruction = true;
        }
    }
    if ( saturn.carry ) {
        saturn.pc += 3;

        int op3 = read_nibbles( saturn.pc, 2 );

        if ( op3 ) {
            if ( op3 & 0x80 )
                op3 |= jumpmasks[ 2 ];
            saturn.pc = ( saturn.pc + op3 ) & 0xfffff;
        } else {
            saturn.pc = pop_return_addr();
        }
    } else {
        saturn.pc += 5;
    }

    return illegal_instruction;
}

static bool step_instruction_0a( void )
{
    bool illegal_instruction = false;
    int op1 = bus_fetch_nibble( saturn.pc + 1 );
    int op2 = bus_fetch_nibble( saturn.pc + 2 );

    if ( op1 < 8 ) {
        switch ( op2 ) {
            case 0: /* A=A+B */
                saturn.pc += 3;
                add_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 1: /* B=B+C */
                saturn.pc += 3;
                add_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 2: /* C=C+A */
                saturn.pc += 3;
                add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ A ], op1 );
                break;
            case 3: /* D=D+C */
                saturn.pc += 3;
                add_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ C ], op1 );
                break;
            case 4: /* A=A+A */
                saturn.pc += 3;
                add_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ A ], op1 );
                break;
            case 5: /* B=B+B */
                saturn.pc += 3;
                add_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ B ], op1 );
                break;
            case 6: /* C=C+C */
                saturn.pc += 3;
                add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ C ], op1 );
                break;
            case 7: /* D=D+D */
                saturn.pc += 3;
                add_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ D ], op1 );
                break;
            case 8: /* B=B+A */
                saturn.pc += 3;
                add_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ A ], op1 );
                break;
            case 9: /* C=C+B */
                saturn.pc += 3;
                add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ B ], op1 );
                break;
            case 0xa: /* A=A+C */
                saturn.pc += 3;
                add_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ C ], op1 );
                break;
            case 0xb: /* C=C+D */
                saturn.pc += 3;
                add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ D ], op1 );
                break;
            case 0xc: /* A=A-1 */
                saturn.pc += 3;
                dec_register( saturn.reg[ A ], op1 );
                break;
            case 0xd: /* B=B-1 */
                saturn.pc += 3;
                dec_register( saturn.reg[ B ], op1 );
                break;
            case 0xe: /* C=C-1 */
                saturn.pc += 3;
                dec_register( saturn.reg[ C ], op1 );
                break;
            case 0xf: /* D=D-1 */
                saturn.pc += 3;
                dec_register( saturn.reg[ D ], op1 );
                break;
            default:
                illegal_instruction = true;
        }
    } else {
        op1 &= 7;
        switch ( op2 ) {
            case 0: /* A=0 */
                saturn.pc += 3;
                zero_register( saturn.reg[ A ], op1 );
                break;
            case 1: /* B=0 */
                saturn.pc += 3;
                zero_register( saturn.reg[ B ], op1 );
                break;
            case 2: /* C=0 */
                saturn.pc += 3;
                zero_register( saturn.reg[ C ], op1 );
                break;
            case 3: /* D=0 */
                saturn.pc += 3;
                zero_register( saturn.reg[ D ], op1 );
                break;
            case 4: /* A=B */
                saturn.pc += 3;
                copy_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 5: /* B=C */
                saturn.pc += 3;
                copy_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 6: /* C=A */
                saturn.pc += 3;
                copy_register( saturn.reg[ C ], saturn.reg[ A ], op1 );
                break;
            case 7: /* D=C */
                saturn.pc += 3;
                copy_register( saturn.reg[ D ], saturn.reg[ C ], op1 );
                break;
            case 8: /* B=A */
                saturn.pc += 3;
                copy_register( saturn.reg[ B ], saturn.reg[ A ], op1 );
                break;
            case 9: /* C=B */
                saturn.pc += 3;
                copy_register( saturn.reg[ C ], saturn.reg[ B ], op1 );
                break;
            case 0xa: /* A=C */
                saturn.pc += 3;
                copy_register( saturn.reg[ A ], saturn.reg[ C ], op1 );
                break;
            case 0xb: /* C=D */
                saturn.pc += 3;
                copy_register( saturn.reg[ C ], saturn.reg[ D ], op1 );
                break;
            case 0xc: /* ABEX */
                saturn.pc += 3;
                exchange_register( saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 0xd: /* BCEX */
                saturn.pc += 3;
                exchange_register( saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 0xe: /* ACEX */
                saturn.pc += 3;
                exchange_register( saturn.reg[ A ], saturn.reg[ C ], op1 );
                break;
            case 0xf: /* CDEX */
                saturn.pc += 3;
                exchange_register( saturn.reg[ C ], saturn.reg[ D ], op1 );
                break;
            default:
                illegal_instruction = true;
        }
    }

    return illegal_instruction;
}

static bool step_instruction_0b( void )
{
    bool illegal_instruction = false;
    int op1 = bus_fetch_nibble( saturn.pc + 1 );
    int op2 = bus_fetch_nibble( saturn.pc + 2 );

    if ( op1 < 8 ) {
        switch ( op2 ) {
            case 0: /* A=A-B */
                saturn.pc += 3;
                sub_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ B ], op1 );
                break;
            case 1: /* B=B-C */
                saturn.pc += 3;
                sub_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ C ], op1 );
                break;
            case 2: /* C=C-A */
                saturn.pc += 3;
                sub_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ A ], op1 );
                break;
            case 3: /* D=D-C */
                saturn.pc += 3;
                sub_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ C ], op1 );
                break;
            case 4: /* A=A+1 */
                saturn.pc += 3;
                inc_register( saturn.reg[ A ], op1 );
                break;
            case 5: /* B=B+1 */
                saturn.pc += 3;
                inc_register( saturn.reg[ B ], op1 );
                break;
            case 6: /* C=C+1 */
                saturn.pc += 3;
                inc_register( saturn.reg[ C ], op1 );
                break;
            case 7: /* D=D+1 */
                saturn.pc += 3;
                inc_register( saturn.reg[ D ], op1 );
                break;
            case 8: /* B=B-A */
                saturn.pc += 3;
                sub_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ A ], op1 );
                break;
            case 9: /* C=C-B */
                saturn.pc += 3;
                sub_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ B ], op1 );
                break;
            case 0xa: /* A=A-C */
                saturn.pc += 3;
                sub_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ C ], op1 );
                break;
            case 0xb: /* C=C-D */
                saturn.pc += 3;
                sub_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ D ], op1 );
                break;
            case 0xc: /* A=B-A */
                saturn.pc += 3;
                sub_register( saturn.reg[ A ], saturn.reg[ B ], saturn.reg[ A ], op1 );
                break;
            case 0xd: /* B=C-B */
                saturn.pc += 3;
                sub_register( saturn.reg[ B ], saturn.reg[ C ], saturn.reg[ B ], op1 );
                break;
            case 0xe: /* C=A-C */
                saturn.pc += 3;
                sub_register( saturn.reg[ C ], saturn.reg[ A ], saturn.reg[ C ], op1 );
                break;
            case 0xf: /* D=C-D */
                saturn.pc += 3;
                sub_register( saturn.reg[ D ], saturn.reg[ C ], saturn.reg[ D ], op1 );
                break;
            default:
                illegal_instruction = true;
        }
    } else {
        op1 &= 7;
        switch ( op2 ) {
            case 0: /* ASL */
                saturn.pc += 3;
                shift_left_register( saturn.reg[ A ], op1 );
                break;
            case 1: /* BSL */
                saturn.pc += 3;
                shift_left_register( saturn.reg[ B ], op1 );
                break;
            case 2: /* CSL */
                saturn.pc += 3;
                shift_left_register( saturn.reg[ C ], op1 );
                break;
            case 3: /* DSL */
                saturn.pc += 3;
                shift_left_register( saturn.reg[ D ], op1 );
                break;
            case 4: /* ASR */
                saturn.pc += 3;
                shift_right_register( saturn.reg[ A ], op1 );
                break;
            case 5: /* BSR */
                saturn.pc += 3;
                shift_right_register( saturn.reg[ B ], op1 );
                break;
            case 6: /* CSR */
                saturn.pc += 3;
                shift_right_register( saturn.reg[ C ], op1 );
                break;
            case 7: /* DSR */
                saturn.pc += 3;
                shift_right_register( saturn.reg[ D ], op1 );
                break;
            case 8: /* A=-A */
                saturn.pc += 3;
                complement_2_register( saturn.reg[ A ], op1 );
                break;
            case 9: /* B=-B */
                saturn.pc += 3;
                complement_2_register( saturn.reg[ B ], op1 );
                break;
            case 0xa: /* C=-C */
                saturn.pc += 3;
                complement_2_register( saturn.reg[ C ], op1 );
                break;
            case 0xb: /* D=-D */
                saturn.pc += 3;
                complement_2_register( saturn.reg[ D ], op1 );
                break;
            case 0xc: /* A=-A-1 */
                saturn.pc += 3;
                complement_1_register( saturn.reg[ A ], op1 );
                break;
            case 0xd: /* B=-B-1 */
                saturn.pc += 3;
                complement_1_register( saturn.reg[ B ], op1 );
                break;
            case 0xe: /* C=-C-1 */
                saturn.pc += 3;
                complement_1_register( saturn.reg[ C ], op1 );
                break;
            case 0xf: /* D=-D-1 */
                saturn.pc += 3;
                complement_1_register( saturn.reg[ D ], op1 );
                break;
            default:
                illegal_instruction = true;
        }
    }

    return illegal_instruction;
}

static bool step_instruction_0c( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 1 ) ) {
        case 0: /* A=A+B */
            saturn.pc += 2;
            add_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 1: /* B=B+C */
            saturn.pc += 2;
            add_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 2: /* C=C+A */
            saturn.pc += 2;
            add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ A ], A_FIELD );
            break;
        case 3: /* D=D+C */
            saturn.pc += 2;
            add_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ C ], A_FIELD );
            break;
        case 4: /* A=A+A */
            saturn.pc += 2;
            add_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ A ], A_FIELD );
            break;
        case 5: /* B=B+B */
            saturn.pc += 2;
            add_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ B ], A_FIELD );
            break;
        case 6: /* C=C+C */
            saturn.pc += 2;
            add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ C ], A_FIELD );
            break;
        case 7: /* D=D+D */
            saturn.pc += 2;
            add_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ D ], A_FIELD );
            break;
        case 8: /* B=B+A */
            saturn.pc += 2;
            add_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ A ], A_FIELD );
            break;
        case 9: /* C=C+B */
            saturn.pc += 2;
            add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ B ], A_FIELD );
            break;
        case 0xa: /* A=A+C */
            saturn.pc += 2;
            add_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xb: /* C=C+D */
            saturn.pc += 2;
            add_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ D ], A_FIELD );
            break;
        case 0xc: /* A=A-1 */
            saturn.pc += 2;
            dec_register( saturn.reg[ A ], A_FIELD );
            break;
        case 0xd: /* B=B-1 */
            saturn.pc += 2;
            dec_register( saturn.reg[ B ], A_FIELD );
            break;
        case 0xe: /* C=C-1 */
            saturn.pc += 2;
            dec_register( saturn.reg[ C ], A_FIELD );
            break;
        case 0xf: /* D=D-1 */
            saturn.pc += 2;
            dec_register( saturn.reg[ D ], A_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_0d( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 1 ) ) {
        case 0: /* A=0 */
            saturn.pc += 2;
            zero_register( saturn.reg[ A ], A_FIELD );
            break;
        case 1: /* B=0 */
            saturn.pc += 2;
            zero_register( saturn.reg[ B ], A_FIELD );
            break;
        case 2: /* C=0 */
            saturn.pc += 2;
            zero_register( saturn.reg[ C ], A_FIELD );
            break;
        case 3: /* D=0 */
            saturn.pc += 2;
            zero_register( saturn.reg[ D ], A_FIELD );
            break;
        case 4: /* A=B */
            saturn.pc += 2;
            copy_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 5: /* B=C */
            saturn.pc += 2;
            copy_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 6: /* C=A */
            saturn.pc += 2;
            copy_register( saturn.reg[ C ], saturn.reg[ A ], A_FIELD );
            break;
        case 7: /* D=C */
            saturn.pc += 2;
            copy_register( saturn.reg[ D ], saturn.reg[ C ], A_FIELD );
            break;
        case 8: /* B=A */
            saturn.pc += 2;
            copy_register( saturn.reg[ B ], saturn.reg[ A ], A_FIELD );
            break;
        case 9: /* C=B */
            saturn.pc += 2;
            copy_register( saturn.reg[ C ], saturn.reg[ B ], A_FIELD );
            break;
        case 0xa: /* A=C */
            saturn.pc += 2;
            copy_register( saturn.reg[ A ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xb: /* C=D */
            saturn.pc += 2;
            copy_register( saturn.reg[ C ], saturn.reg[ D ], A_FIELD );
            break;
        case 0xc: /* ABEX */
            saturn.pc += 2;
            exchange_register( saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 0xd: /* BCEX */
            saturn.pc += 2;
            exchange_register( saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xe: /* ACEX */
            saturn.pc += 2;
            exchange_register( saturn.reg[ A ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xf: /* CDEX */
            saturn.pc += 2;
            exchange_register( saturn.reg[ C ], saturn.reg[ D ], A_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_0e( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 1 ) ) {
        case 0: /* A=A-B */
            saturn.pc += 2;
            sub_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ B ], A_FIELD );
            break;
        case 1: /* B=B-C */
            saturn.pc += 2;
            sub_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ C ], A_FIELD );
            break;
        case 2: /* C=C-A */
            saturn.pc += 2;
            sub_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ A ], A_FIELD );
            break;
        case 3: /* D=D-C */
            saturn.pc += 2;
            sub_register( saturn.reg[ D ], saturn.reg[ D ], saturn.reg[ C ], A_FIELD );
            break;
        case 4: /* A=A+1 */
            saturn.pc += 2;
            inc_register( saturn.reg[ A ], A_FIELD );
            break;
        case 5: /* B=B+1 */
            saturn.pc += 2;
            inc_register( saturn.reg[ B ], A_FIELD );
            break;
        case 6: /* C=C+1 */
            saturn.pc += 2;
            inc_register( saturn.reg[ C ], A_FIELD );
            break;
        case 7: /* D=D+1 */
            saturn.pc += 2;
            inc_register( saturn.reg[ D ], A_FIELD );
            break;
        case 8: /* B=B-A */
            saturn.pc += 2;
            sub_register( saturn.reg[ B ], saturn.reg[ B ], saturn.reg[ A ], A_FIELD );
            break;
        case 9: /* C=C-B */
            saturn.pc += 2;
            sub_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ B ], A_FIELD );
            break;
        case 0xa: /* A=A-C */
            saturn.pc += 2;
            sub_register( saturn.reg[ A ], saturn.reg[ A ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xb: /* C=C-D */
            saturn.pc += 2;
            sub_register( saturn.reg[ C ], saturn.reg[ C ], saturn.reg[ D ], A_FIELD );
            break;
        case 0xc: /* A=B-A */
            saturn.pc += 2;
            sub_register( saturn.reg[ A ], saturn.reg[ B ], saturn.reg[ A ], A_FIELD );
            break;
        case 0xd: /* B=C-B */
            saturn.pc += 2;
            sub_register( saturn.reg[ B ], saturn.reg[ C ], saturn.reg[ B ], A_FIELD );
            break;
        case 0xe: /* C=A-C */
            saturn.pc += 2;
            sub_register( saturn.reg[ C ], saturn.reg[ A ], saturn.reg[ C ], A_FIELD );
            break;
        case 0xf: /* D=C-D */
            saturn.pc += 2;
            sub_register( saturn.reg[ D ], saturn.reg[ C ], saturn.reg[ D ], A_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static bool step_instruction_0f( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc + 1 ) ) {
        case 0: /* ASL */
            saturn.pc += 2;
            shift_left_register( saturn.reg[ A ], A_FIELD );
            break;
        case 1: /* BSL */
            saturn.pc += 2;
            shift_left_register( saturn.reg[ B ], A_FIELD );
            break;
        case 2: /* CSL */
            saturn.pc += 2;
            shift_left_register( saturn.reg[ C ], A_FIELD );
            break;
        case 3: /* DSL */
            saturn.pc += 2;
            shift_left_register( saturn.reg[ D ], A_FIELD );
            break;
        case 4: /* ASR */
            saturn.pc += 2;
            shift_right_register( saturn.reg[ A ], A_FIELD );
            break;
        case 5: /* BSR */
            saturn.pc += 2;
            shift_right_register( saturn.reg[ B ], A_FIELD );
            break;
        case 6: /* CSR */
            saturn.pc += 2;
            shift_right_register( saturn.reg[ C ], A_FIELD );
            break;
        case 7: /* DSR */
            saturn.pc += 2;
            shift_right_register( saturn.reg[ D ], A_FIELD );
            break;
        case 8: /* A=-A */
            saturn.pc += 2;
            complement_2_register( saturn.reg[ A ], A_FIELD );
            break;
        case 9: /* B=-B */
            saturn.pc += 2;
            complement_2_register( saturn.reg[ B ], A_FIELD );
            break;
        case 0xa: /* C=-C */
            saturn.pc += 2;
            complement_2_register( saturn.reg[ C ], A_FIELD );
            break;
        case 0xb: /* D=-D */
            saturn.pc += 2;
            complement_2_register( saturn.reg[ D ], A_FIELD );
            break;
        case 0xc: /* A=-A-1 */
            saturn.pc += 2;
            complement_1_register( saturn.reg[ A ], A_FIELD );
            break;
        case 0xd: /* B=-B-1 */
            saturn.pc += 2;
            complement_1_register( saturn.reg[ B ], A_FIELD );
            break;
        case 0xe: /* C=-C-1 */
            saturn.pc += 2;
            complement_1_register( saturn.reg[ C ], A_FIELD );
            break;
        case 0xf: /* D=-D-1 */
            saturn.pc += 2;
            complement_1_register( saturn.reg[ D ], A_FIELD );
            break;
        default:
            illegal_instruction = true;
    }

    return illegal_instruction;
}

static void step_instruction( void )
{
    bool illegal_instruction = false;

    switch ( bus_fetch_nibble( saturn.pc ) ) {
        case 0:
            illegal_instruction = step_instruction_00();
            break;
        case 1:
            illegal_instruction = step_instruction_01();
            break;
        case 2:
            illegal_instruction = step_instruction_02();
            break;
        case 3:
            illegal_instruction = step_instruction_03();
            break;
        case 4:
            illegal_instruction = step_instruction_04();
            break;
        case 5:
            illegal_instruction = step_instruction_05();
            break;
        case 6:
            illegal_instruction = step_instruction_06();
            break;
        case 7:
            illegal_instruction = step_instruction_07();
            break;
        case 8:
            illegal_instruction = step_instruction_08();
            break;
        case 9:
            illegal_instruction = step_instruction_09();
            break;
        case 0xa:
            illegal_instruction = step_instruction_0a();
            break;
        case 0xb:
            illegal_instruction = step_instruction_0b();
            break;
        case 0xc:
            illegal_instruction = step_instruction_0c();
            break;
        case 0xd:
            illegal_instruction = step_instruction_0d();
            break;
        case 0xe:
            illegal_instruction = step_instruction_0e();
            break;
        case 0xf:
            illegal_instruction = step_instruction_0f();
            break;
        default:
            illegal_instruction = true;
    }

    if ( illegal_instruction )
        illegal_count++;
}

