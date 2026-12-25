/*--------------------------------------------------------------------------*/
/*------------------------------ File test.cpp -----------------------------*/
/*--------------------------------------------------------------------------*/
/** @file
 * Tests for SATBlock: the factory, the DIMACS CNF and WCNF readers on
 * hand-made cases and on an instance of the SATLIB collection, the abstract
 * representation, the feasibility check and the violated weight, the
 * Solution, the round trips through netCDF and through the writer, the
 * changes of the weights and the added clauses, the clauses switched off
 * and on, the methods registered in the methods factory, what each physical
 * Modification says it changes [see Modification::changes()], the
 * structures out of the groups of the variables, and the SATSolver, OLL
 * included, on random instances and on instances of the MaxSAT Evaluation,
 * and the lock it takes of the SATBlock in compute().
 *
 * \author Donato Meoli \n
 *         Dipartimento di Informatica \n
 *         Universita' di Pisa \n
 *
 * \copyright &copy; by Donato Meoli
 */
/*--------------------------------------------------------------------------*/
/*------------------------------ INCLUDES ----------------------------------*/
/*--------------------------------------------------------------------------*/

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <latch>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "ColVariableSolution.h"
#include "FakeSolver.h"
#include "LinearFunction.h"
#include "SATBlock.h"
#if defined( SATBLOCK_HAS_CADICAL ) || defined( SATBLOCK_HAS_MINISAT )
 #define SATBLOCK_HAS_SATSOLVER
 #include "SATSolver.h"
 #include <filesystem>
#endif

// the checks hold in every build type, Release included
#undef NDEBUG
#include <cassert>

/*--------------------------------------------------------------------------*/
/*-------------------------------- USING -----------------------------------*/
/*--------------------------------------------------------------------------*/

using namespace SMSpp_di_unipi_it;

/*--------------------------------------------------------------------------*/
/*------------------------------ FUNCTIONS ---------------------------------*/
/*--------------------------------------------------------------------------*/

/// loads a SATBlock out of a string in the given format

static bool same( std::span< const int > a , const SATBlock::Clause & b )
{
 return( std::equal( a.begin() , a.end() , b.begin() , b.end() ) );
 }

/*--------------------------------------------------------------------------*/

static void load_string( SATBlock & b , const std::string & text ,
			 char frmt = 0 )
{
 std::istringstream in( text );
 b.load( in , frmt );
 }

/*--------------------------------------------------------------------------*/
/// true if loading the given text throws std::invalid_argument

static bool load_throws( const std::string & text , char frmt = 0 )
{
 SATBlock b;
 try {
  load_string( b , text , frmt );
  }
 catch( std::invalid_argument & ) {
  return( true );
  }
 return( false );
 }

/*--------------------------------------------------------------------------*/
/// sets the ColVariable x of b to the bits of mask, and each r to 1 if its
/// clause is violated

static void set_values( SATBlock & b , unsigned long mask )
{
 if( b.has_variables() )
  for( unsigned int i = 0 ; i < b.get_number_variables() ; ++i )
   b.var( i ).set_value( ( mask >> i ) & 1 );
 for( unsigned int c = 0 ; c < b.get_number_clauses() ; ++c ) {
  const auto & cl = b.get_clauses()[ c ];
  const bool sat = std::any_of( cl.begin() , cl.end() , [ mask ]( int l ) {
   return( bool( ( mask >> ( std::abs( l ) - 1 ) ) & 1 ) == ( l > 0 ) ); } );
  if( ! b.get_violation( c ).is_fixed() )
   b.get_violation( c ).set_value( sat ? 0 : 1 );
  }
 }

/*--------------------------------------------------------------------------*/
/// true if all the rows of the clauses of b are satisfied by the values of
/// its ColVariable

static bool rows_feasible( SATBlock & b )
{
 bool all = true;
 for( unsigned int c = 0 ; c < b.get_number_clauses() ; ++c ) {
  auto & row = b.get_clause_constraint( c );
  row.compute();
  all = all && row.feasible();
  }
 return( all );
 }

/*--------------------------------------------------------------------------*/
/// the value of the Objective of b at the values of its ColVariable

static double objective_value( SATBlock & b )
{
 auto obj = static_cast< FRealObjective * >( b.get_objective() );
 obj->compute();
 return( obj->value() );
 }

/*--------------------------------------------------------------------------*/

static void test_factory( void )
{
 auto block = Block::new_Block( "SATBlock" );
 assert( block && dynamic_cast< SATBlock * >( block ) );
 delete block;
 }

/*--------------------------------------------------------------------------*/

static void test_load( void )
{
 // comments anywhere, a clause over two lines, a repeated literal, a
 // tautology and an empty clause
 SATBlock b;
 load_string( b , "c a comment\n"
		  "p cnf 3 5\n"
		  "1 -2 0\n"
		  "c another comment\n"
		  "2 3\n"
		  "  -1 0 3 3 -2 0\n"
		  "1 -1 2 0\n"
		  "0\n" );
 assert( b.get_number_variables() == 3 );
 assert( b.get_number_clauses() == 5 );
 const auto & c = b.get_clauses();
 assert( ( same( c[ 0 ] , SATBlock::Clause{ 1 , -2 } ) ) &&
	 ( same( c[ 1 ] , SATBlock::Clause{ 2 , 3 , -1 } ) ) &&
	 ( same( c[ 2 ] , SATBlock::Clause{ 3 , -2 } ) ) &&
	 ( same( c[ 3 ] , SATBlock::Clause{ 1 , -1 , 2 } ) ) && c[ 4 ].empty() );
 assert( b.is_tautology( 3 ) && ! b.is_tautology( 0 ) );

 // reading stops at the m-th clause and at a line beginning with '%'
 SATBlock s;
 load_string( s , "p cnf 2 1\n1 2 0\n-1 -2 0\n" );
 assert( s.get_number_clauses() == 1 );
 assert( load_throws( "p cnf 2 2\n1 2 0\n%\n-1 0\n" ) );

 // the errors
 assert( load_throws( "1 2 0\n" , 'D' ) );              // no header
 assert( load_throws( "p dnf 2 1\n1 2 0\n" ) );        // not cnf
 assert( load_throws( "p cnf 2 1\n1 3 0\n" ) );        // out of range
 assert( load_throws( "p cnf 2 2\n1 2 0\n" ) );        // too few clauses
 assert( load_throws( "p cnf 2 1\n1 x 0\n" ) );        // not a literal

 // loading again replaces everything
 load_string( s , "p cnf 4 2\n1 2 3 4 0\n-4 0\n" );
 assert( ( s.get_number_variables() == 4 ) &&
	 ( s.get_number_clauses() == 2 ) );
 assert( s.all_hard() );
 }

/*--------------------------------------------------------------------------*/

static void test_load_wcnf( void )
{
 const auto inf = Inf< double >();

 // up to 2021, with top: weight 10 and more is hard
 SATBlock o;
 load_string( o , "c old format\n"
		  "p wcnf 3 4 10\n"
		  "10 1 -2 0\n"
		  "3 2 0\n"
		  "c a comment\n"
		  "7 -1 3 3 0\n"
		  "12 -3 0\n" );
 assert( ( o.get_number_variables() == 3 ) &&
	 ( o.get_number_clauses() == 4 ) );
 assert( ( o.get_weights() == SATBlock::v_Weight{ inf , 3 , 7 , inf } ) );
 assert( ( same( o.get_clauses()[ 2 ] , SATBlock::Clause{ -1 , 3 } ) ) );
 assert( o.is_hard( 0 ) && ! o.is_hard( 1 ) && ! o.all_hard() );

 // up to 2021, without top: all soft
 SATBlock t;
 load_string( t , "p wcnf 2 2\n5 1 0\n1000000 -1 2 0\n" , 'W' );
 assert( ( t.get_weights() == SATBlock::v_Weight{ 5 , 1000000 } ) );

 // from 2022 on: "h" or the weight, the variables are the largest one
 SATBlock n;
 load_string( n , "c new format\n"
		  "h 1 -2 0\n"
		  "4 2 0\n"
		  "\n"
		  "2.5 -5 0\n"
		  "h 0\n" );
 assert( ( n.get_number_variables() == 5 ) &&
	 ( n.get_number_clauses() == 4 ) );
 assert( ( n.get_weights() == SATBlock::v_Weight{ inf , 4 , 2.5 , inf } ) );
 assert( n.get_clauses()[ 3 ].empty() );

 // the errors
 assert( load_throws( "p wcnf 2 1\n1 2 0\n" , 'D' ) );    // not cnf
 assert( load_throws( "p cnf 2 1\n1 2 0\n" , 'W' ) );     // not wcnf
 assert( load_throws( "p wcnf 2 1\n-1 2 0\n" ) );         // negative
 assert( load_throws( "p wcnf 2 1\n1 2\n" ) );            // no 0
 assert( load_throws( "h 1 2\n" ) );                      // no 0
 assert( load_throws( "x 1 0\n" ) );                      // not a weight
 assert( load_throws( "c only comments\n" ) );            // nothing
 SATBlock w;
 bool thrown = false;
 try {
  w.load( 2 , { { 1 } , { 2 } } , { 1 } );                // one weight short
  }
 catch( std::invalid_argument & ) {
  thrown = true;
  }
 assert( thrown );
 }

/*--------------------------------------------------------------------------*/

static void test_abstract( void )
{
 SATBlock b;
 load_string( b , "p cnf 3 4\n1 -2 0\n2 3 0\n1 -1 0\n-3 0\n" );
 b.generate_abstract_constraints();
 b.generate_objective();

 const auto & x = b.get_variables();
 const auto & c = b.get_clause_constraints();
 assert( ( x.size() == 3 ) && ( c.size() == 4 ) );
 assert( b.get_static_variable_groups().size() == 2 );
 assert( b.get_static_constraint_groups().size() == 1 );
 assert( x[ 0 ].get_type() == ColVariable::kBinary );

 // clause 0 is x0 - x1 + r0 >= 0, r0 being fixed to 0 since it is hard
 auto lf = static_cast< const LinearFunction * >( c[ 0 ].get_function() );
 assert( lf->get_num_active_var() == 3 );
 assert( ( lf->get_coefficient( 0 ) == 1 ) &&
	 ( lf->get_coefficient( 1 ) == -1 ) &&
	 ( lf->get_coefficient( 2 ) == 1 ) );
 assert( ( c[ 0 ].get_lhs() == 0 ) &&
	 ( c[ 0 ].get_rhs() == Inf< double >() ) );
 assert( b.get_violation( 0 ).is_fixed() &&
	 ( b.get_violation( 0 ).get_value() == 0 ) );

 // the tautology is the row r2 >= -INF
 assert( ( c[ 2 ].get_lhs() == - Inf< double >() ) &&
	 ( static_cast< const LinearFunction * >( c[ 2 ].get_function()
					      )->get_num_active_var() == 1 ) );

 // the rows agree with is_feasible() on every assignment, and the Objective
 // is 0, all the clauses being hard
 for( unsigned long mask = 0 ; mask < 8 ; ++mask ) {
  set_values( b , mask );
  assert( b.is_feasible() == rows_feasible( b ) );
  assert( objective_value( b ) == 0 );
  }
 // x0 = true, x1 = true, x2 = false is the only assignment satisfying all
 for( unsigned long mask = 0 ; mask < 8 ; ++mask ) {
  set_values( b , mask );
  assert( b.is_feasible() == ( mask == 3 ) );
  }
 }

/*--------------------------------------------------------------------------*/

static void test_soft( void )
{
 // hard: x0 or not x1; soft: x1 (weight 3), x2 (weight 2), a soft
 // tautology and a soft clause with a variable twice
 SATBlock b;
 load_string( b , "h 1 -2 0\n3 2 0\n2 3 0\n1 1 -1 0\n4 -1 -1 3 0\n" );
 b.generate_objective();
 b.generate_abstract_constraints();

 // the r of the soft clauses are free, that of the hard one is fixed
 assert( b.get_violation( 0 ).is_fixed() &&
	 ( ! b.get_violation( 1 ).is_fixed() ) );

 // feasibility looks at the hard clause only, the weight at the soft ones,
 // and the MILP formulation agrees with both
 for( unsigned long mask = 0 ; mask < 8 ; ++mask ) {
  set_values( b , mask );
  const bool x0 = mask & 1 , x1 = mask & 2 , x2 = mask & 4;
  assert( b.is_feasible() == ( x0 || ! x1 ) );
  const double w = ( x1 ? 0 : 3 ) + ( x2 ? 0 : 2 ) +
                   ( ( ( ! x0 ) || x2 ) ? 0 : 4 );
  assert( b.get_violated_weight() == w );
  assert( rows_feasible( b ) == b.is_feasible() );
  assert( objective_value( b ) == w );
  }

 // an r left at 0 for a soft clause the x violate, as a point read before
 // the clause was added has it, makes the abstract point unfeasible, not
 // the physical one; at 1 it is feasible in both
 set_values( b , 1 );  // x0 = true, x1 = x2 = false: soft clause 1 violated
 b.get_violation( 1 ).set_value( 0 );
 assert( b.is_feasible() && ( ! b.is_feasible( true ) ) );
 assert( ! rows_feasible( b ) );
 b.get_violation( 1 ).set_value( 1 );
 assert( b.is_feasible() && b.is_feasible( true ) && rows_feasible( b ) );
 }

/*--------------------------------------------------------------------------*/

static void test_solution( void )
{
 SATBlock b;
 load_string( b , "p cnf 3 1\n1 2 3 0\n" );
 b.generate_abstract_variables();
 set_values( b , 5 );

 auto sol = b.get_Solution( nullptr , false );
 assert( dynamic_cast< ColVariableSolution * >( sol ) );
 set_values( b , 0 );
 sol->write( & b );
 assert( ( b.get_variables()[ 0 ].get_value() == 1 ) &&
	 ( b.get_variables()[ 1 ].get_value() == 0 ) &&
	 ( b.get_variables()[ 2 ].get_value() == 1 ) );
 delete sol;
 }

/*--------------------------------------------------------------------------*/

static void test_round_trips( void )
{
 SATBlock b;
 load_string( b , "p cnf 4 4\n1 -2 0\n2 3 -4 0\n4 0\n-1 -3 0\n" );

 // netCDF
 const char * file = "SATBlock_unit_test.nc4";
 {
  netCDF::NcFile f( file , netCDF::NcFile::replace );
  auto g = f.addGroup( "Block" );
  b.serialize( g );
  }
 {
  netCDF::NcFile f( file , netCDF::NcFile::read );
  auto d = Block::new_Block( f.getGroup( "Block" ) );
  auto s = dynamic_cast< SATBlock * >( d );
  assert( s && ( s->get_number_variables() == 4 ) &&
	  ( s->get_clauses() == b.get_clauses() ) );
  delete d;
  }
 std::remove( file );

 // the DIMACS writer and the reader
 SATBlock p;
 std::ostringstream full;
 b.print( full , 'C' );
 load_string( p , full.str() );
 assert( ( p.get_number_variables() == 4 ) &&
	 ( p.get_clauses() == b.get_clauses() ) && p.all_hard() );

 // the same with weights, one that is not an integer among them
 SATBlock w;
 load_string( w , "h 1 -2 0\n0.1 2 3 -4 0\n7 4 0\nh -1 -3 0\n" );
 {
  netCDF::NcFile f( file , netCDF::NcFile::replace );
  auto g = f.addGroup( "Block" );
  w.serialize( g );
  }
 {
  netCDF::NcFile f( file , netCDF::NcFile::read );
  auto d = Block::new_Block( f.getGroup( "Block" ) );
  auto s = dynamic_cast< SATBlock * >( d );
  assert( s && ( s->get_clauses() == w.get_clauses() ) &&
	  ( s->get_weights() == w.get_weights() ) );
  delete d;
  }
 std::remove( file );

 SATBlock q;
 std::ostringstream wfull;
 w.print( wfull , 'C' );
 load_string( q , wfull.str() , 'W' );
 assert( ( q.get_number_variables() == 4 ) &&
	 ( q.get_clauses() == w.get_clauses() ) &&
	 ( q.get_weights() == w.get_weights() ) );

 // the clauses off: a hard one and a soft one, whose weights netCDF keeps,
 // and which come back on with them; a wrong indicator changes nothing
 const std::vector< int > off = { 0 , 1 , 0 };
 w.chg_active( off , Block::Range( 0 , 3 ) );
 const auto inf = Inf< double >();
 assert( ( ! w.is_active( 0 ) ) && w.is_active( 1 ) &&
	 ( ! w.is_active( 2 ) ) && ( ! w.is_hard( 0 ) ) &&
	 ( w.get_weights() == SATBlock::v_Weight( { 0 , 0.1 , 0 , inf } ) ) );
 const std::vector< int > bad = { 1 , 2 };
 bool threw = false;
 try { w.chg_active( bad , Block::Subset( { 0 , 1 } ) ); }
 catch( std::invalid_argument & ) { threw = true; }
 assert( threw && ( ! w.is_active( 0 ) ) );
 {
  netCDF::NcFile f( file , netCDF::NcFile::replace );
  auto g = f.addGroup( "Block" );
  w.serialize( g );
  }
 {
  netCDF::NcFile f( file , netCDF::NcFile::read );
  auto d = Block::new_Block( f.getGroup( "Block" ) );
  auto s = dynamic_cast< SATBlock * >( d );
  assert( s && ( s->get_clauses() == w.get_clauses() ) &&
	  ( s->get_weights() == w.get_weights() ) );
  std::vector< int > sa( 4 ) , wa( 4 );
  std::vector< double > sw( 4 ) , ww( 4 );
  s->get_active( sa , Block::Range( 0 , 4 ) );
  w.get_active( wa , Block::Range( 0 , 4 ) );
  s->get_weights( sw , Block::Range( 0 , 4 ) );
  w.get_weights( ww , Block::Range( 0 , 4 ) );
  assert( ( sa == wa ) && ( sw == ww ) &&
	  ( ww == std::vector< double >( { inf , 0.1 , 7 , inf } ) ) );

  // a weight given to a clause off is kept for when it is switched on
  const std::vector< double > nw = { 5 };
  s->chg_weights( nw , Block::Range( 2 , 3 ) );
  assert( s->get_weights()[ 2 ] == 0 );
  const std::vector< int > on = { 1 , 1 };
  s->chg_active( on , Block::Subset( { 2 , 0 } ) );
  assert( s->is_hard( 0 ) && ( s->get_weights()[ 2 ] == 5 ) );
  delete d;
  }
 std::remove( file );
 }

/*--------------------------------------------------------------------------*/
/// a random instance of n variables in groups: clauses of 1 to 3 literals,
/// some hard, some tautologies, an empty one now and then, costs of either
/// sign, and groups among 0 to G - 1, some of which may be empty

static void random_grouped( SATBlock & b , unsigned n , unsigned G )
{
 const auto inf = Inf< double >();
 const unsigned m = n + std::rand() % ( 3 * n );
 SATBlock::v_Clause clauses( m );
 SATBlock::v_Weight weights( m );
 for( unsigned c = 0 ; c < m ; ++c ) {
  if( std::rand() % 40 ) {  // the empty clause otherwise
   const unsigned len = 1 + std::rand() % 3;
   for( unsigned l = 0 ; l < len ; ++l )
    clauses[ c ].push_back( ( 1 + std::rand() % n ) *
			    ( std::rand() % 2 ? 1 : -1 ) );
   }
  weights[ c ] = ( std::rand() % 3 == 0 ) ? inf : 1 + std::rand() % 20;
  }
 b.load( n , std::move( clauses ) , std::move( weights ) );

 std::vector< double > costs( n );
 for( auto & c : costs )
  c = int( std::rand() % 21 ) - 10;
 b.chg_costs( costs , Block::Range( 0 , n ) );

 std::vector< int > groups( n );
 for( auto & g : groups )
  g = std::rand() % G;
 b.set_variable_groups( std::move( groups ) );
 }

/*--------------------------------------------------------------------------*/
/// a SATBlock with the instance of u and the structure type

static void load_structured( SATBlock & b , const SATBlock & u , int type )
{
 const auto n = u.get_number_variables();
 b.load( n , u.get_clauses().to_vectors() ,
	 SATBlock::v_Weight( u.get_weights() ) );
 b.chg_costs( u.get_costs() , Block::Range( 0 , n ) );
 b.set_variable_groups( std::vector< int >( u.get_variable_groups() ) );
 SimpleConfiguration< int > strc( type );
 b.set_structure( & strc );
 }

/*--------------------------------------------------------------------------*/
/// gives b, which has a structure, the values that u, the same instance
/// without it, has: the x of the sub-Block, the copies equal to their
/// originals, and each r as the one of its clause in u

static void set_structured_values( SATBlock & b , const SATBlock & u )
{
 for( unsigned int i = 0 ; i < b.get_number_variables() ; ++i )
  b.var( i ).set_value( u.var( i ).get_value() );

 if( b.get_structure_type() == SATBlock::kDecomposition )
  for( const auto & row : b.get_linking_constraints() ) {
   auto lf = static_cast< const LinearFunction * >(
				   const_cast< FRowConstraint & >( row ).get_function() );
   ColVariable * copy = nullptr;
   double value = 0;
   for( unsigned int k = 0 ; k < 2 ; ++k ) {
    auto x = static_cast< ColVariable * >( lf->get_active_var( k ) );
    if( lf->get_coefficient( k ) > 0 )
     copy = x;
    else
     value = x->get_value();
    }
   copy->set_value( value );
   }

 for( unsigned int c = 0 ; c < b.get_number_clauses() ; ++c ) {
  if( b.is_hard( c ) && b.is_linking( c ) &&
      ( b.get_structure_type() == SATBlock::kRelaxation ) ) {
   bool threw = false;  // a hard linking clause of the relaxation has no r
   try { (void) b.get_violation( c ); }
   catch( std::logic_error & ) { threw = true; }
   assert( threw );
   continue;
   }
  auto & r = b.get_violation( c );
  if( ! r.is_fixed() )
   r.set_value( u.get_violation( c ).get_value() );
  }
 }

/*--------------------------------------------------------------------------*/
/// the same random change to u, without a structure, and to b, with one: the
/// costs of some variables, the weights of some clauses (a linking clause of
/// kRelaxation staying hard or soft), some clauses switched off or on (a
/// linking clause of kRelaxation staying as it is) or a clause inside a
/// group added; the first three are called on b either directly or through
/// the methods factory, by the names a SimpleDataMapping uses

static void random_change( SATBlock & u , SATBlock & b )
{
 const auto inf = Inf< double >();
 const unsigned n = u.get_number_variables();
 const bool relax = ( b.get_structure_type() == SATBlock::kRelaxation );
 const bool reg = ( std::rand() % 2 == 0 );
 switch( std::rand() % 4 ) {
  case( 0 ): {
   std::vector< double > c( n );
   for( auto & ci : c )
    ci = int( std::rand() % 21 ) - 10;
   u.chg_costs( c , Block::Range( 0 , n ) );
   if( reg ) {
    const auto f = Block::get_method_fs< Block::MF_dbl_sp , Block::Range >(
						      "SATBlock::chg_costs" );
    assert( f );
    std::invoke( *f , & b , Block::MF_dbl_sp( c ) , Block::Range( 0 , n ) ,
		 eNoBlck , eNoBlck );
    }
   else
    b.chg_costs( c , Block::Range( 0 , n ) );
   std::vector< double > bc( n );
   b.get_costs( bc , Block::Range( 0 , n ) );
   assert( bc == c );
   break;
   }
  case( 1 ): {
   Block::Subset nms;
   std::vector< double > w;
   for( unsigned i = 0 ; i < u.get_number_clauses() ; ++i )
    if( std::rand() % 3 == 0 ) {
     double wi = ( std::rand() % 3 == 0 ) ? inf : 1 + std::rand() % 20;
     if( b.is_linking( i ) && relax )
      wi = u.is_hard( i ) ? inf : 1 + std::rand() % 20;
     nms.push_back( i );
     w.push_back( wi );
     }
   u.chg_weights( w , Block::Subset( nms ) );
   std::vector< double > bw( nms.size() );
   const Block::Subset q( nms );
   if( reg ) {
    const auto f = Block::get_method_fs< Block::MF_dbl_sp , Block::Subset && ,
					 bool >( "SATBlock::chg_weights" );
    assert( f );
    std::invoke( *f , & b , Block::MF_dbl_sp( w ) , std::move( nms ) , false ,
		 eNoBlck , eNoBlck );
    const auto g = Block::get_query_fs< Block::MF_dbl_msp ,
					Block::c_Subset & , bool >(
						     "SATBlock::get_weights" );
    assert( g );
    std::invoke( *g , & b , Block::MF_dbl_msp( bw ) , q , false );
    }
   else {
    b.chg_weights( w , std::move( nms ) );
    b.get_weights( bw , q );
    }
   assert( bw == w );  // the weights given, also those of the clauses off
   break;
   }
  case( 2 ): {
   Block::Subset nms;
   std::vector< int > a;
   for( unsigned i = 0 ; i < u.get_number_clauses() ; ++i )
    if( std::rand() % 3 == 0 ) {
     int ai = ( std::rand() % 2 == 0 ) ? 1 : 0;
     if( b.is_linking( i ) && relax )
      ai = u.is_active( i ) ? 1 : 0;
     nms.push_back( i );
     a.push_back( ai );
     }
   u.chg_active( a , Block::Subset( nms ) );
   if( reg ) {
    const auto f = Block::get_method_fs< Block::MF_int_sp , Block::Subset && ,
					 bool >( "SATBlock::chg_active" );
    assert( f );
    std::invoke( *f , & b , Block::MF_int_sp( a ) , std::move( nms ) , false ,
		 eNoBlck , eNoBlck );
    }
   else
    b.chg_active( a , std::move( nms ) );
   const auto m = u.get_number_clauses();
   std::vector< int > ua( m ) , ba( m );
   u.get_active( ua , Block::Range( 0 , m ) );
   b.get_active( ba , Block::Range( 0 , m ) );
   assert( ( ua == ba ) && ( u.get_weights() == b.get_weights() ) );
   break;
   }
  default: {  // a clause on the variables of the group of the first one
   const auto & g = u.get_variable_groups();
   const int v0 = std::rand() % n;
   SATBlock::Clause cl{ ( v0 + 1 ) * ( std::rand() % 2 ? 1 : -1 ) };
   for( unsigned v = 0 ; v < n ; ++v )
    if( ( g[ v ] == g[ v0 ] ) && ( int( v ) != v0 ) &&
	( std::rand() % 3 == 0 ) )
     cl.push_back( int( v + 1 ) * ( std::rand() % 2 ? 1 : -1 ) );
   const double w = ( std::rand() % 3 == 0 ) ? inf : 1 + std::rand() % 20;
   u.add_clauses( { cl } , { w } );
   b.add_clauses( { cl } , { w } );
   }
  }
 }

/*--------------------------------------------------------------------------*/
/// the structures against the SATBlock without them, on all the assignments
/// of random instances, and the cases that must throw

static void test_structure( void )
{
 // what must throw
 {
  SATBlock b;
  load_string( b , "p cnf 3 2\n1 2 0\n-2 3 0\n" );
  SimpleConfiguration< int > relax( SATBlock::kRelaxation );
  SimpleConfiguration< double > wrong( 1 );
  SimpleConfiguration< int > unknown( 3 );
  bool threw = false;
  try { b.set_structure( & relax ); }  // no groups
  catch( std::logic_error & ) { threw = true; }
  assert( threw );
  threw = false;
  try { b.set_variable_groups( { 0 , 1 } ); }  // one group too few
  catch( std::invalid_argument & ) { threw = true; }
  assert( threw );
  threw = false;
  try { b.set_variable_groups( { 0 , -1 , 1 } ); }
  catch( std::invalid_argument & ) { threw = true; }
  assert( threw );
  b.set_variable_groups( { 0 , 0 , 1 } );
  threw = false;
  try { b.set_structure( & wrong ); }
  catch( std::invalid_argument & ) { threw = true; }
  assert( threw );
  threw = false;
  try { b.set_structure( & unknown ); }
  catch( std::invalid_argument & ) { threw = true; }
  assert( threw );
  b.set_structure();  // nobody is choosing: nothing happens
  assert( b.get_structure_type() == SATBlock::kNoStructure );

  b.set_structure( & relax );
  assert( ( b.get_structure_type() == SATBlock::kRelaxation ) &&
	  ( b.get_nested_Blocks().size() == 2 ) );
  assert( ( ! b.is_linking( 0 ) ) && b.is_linking( 1 ) );
  threw = false;
  try { b.set_variable_groups( { 0 , 0 , 0 } ); }
  catch( std::logic_error & ) { threw = true; }
  assert( threw );
  // the hard linking clause 1 cannot turn soft, since its r would have to
  // appear, nor can a linking clause be added, and nothing changes
  std::vector< double > w = { 1 };
  threw = false;
  try { b.chg_weights( w , Block::Range( 1 , 2 ) ); }
  catch( std::logic_error & ) { threw = true; }
  assert( threw && b.is_hard( 1 ) );
  std::vector< int > off = { 0 };
  threw = false;
  try { b.chg_active( off , Block::Range( 1 , 2 ) ); }
  catch( std::logic_error & ) { threw = true; }
  assert( threw && b.is_hard( 1 ) && b.is_active( 1 ) );
  threw = false;
  try { b.add_clauses( { { 1 } , { -1 , 3 } } ); }
  catch( std::logic_error & ) { threw = true; }
  assert( threw && ( b.get_number_clauses() == 2 ) );
  // a clause of a group and a cost go to the sub-Block
  b.add_clauses( { { -3 } } , { 4 } );
  b.chg_costs( w , Block::Range( 2 , 3 ) );
  auto & sub1 = *static_cast< SATBlock * >( b.get_nested_Blocks()[ 1 ] );
  assert( ( sub1.get_number_clauses() == 1 ) &&
	  ( sub1.get_weights()[ 0 ] == 4 ) && ( sub1.get_costs()[ 0 ] == 1 ) );

  // back to no structure and to the other one, before the abstract
  // representation; after it, no more
  SimpleConfiguration< int > none( SATBlock::kNoStructure );
  b.set_structure( & none );
  assert( b.get_nested_Blocks().empty() );
  SimpleConfiguration< int > dec( SATBlock::kDecomposition );
  b.set_structure( & dec );
  b.generate_abstract_variables();
  threw = false;
  try { b.set_structure( & relax ); }
  catch( std::logic_error & ) { threw = true; }
  assert( threw );

  // the groups go through netCDF, the structure does not
  const char * file = "SATBlock_unit_test.nc4";
  {
   netCDF::NcFile f( file , netCDF::NcFile::replace );
   auto g = f.addGroup( "Block" );
   b.serialize( g );
   }
  {
   netCDF::NcFile f( file , netCDF::NcFile::read );
   auto d = Block::new_Block( f.getGroup( "Block" ) );
   auto s = dynamic_cast< SATBlock * >( d );
   assert( s && ( s->get_variable_groups() == b.get_variable_groups() ) &&
	   ( s->get_structure_type() == SATBlock::kNoStructure ) );
   delete d;
   }
  std::remove( file );
  }

 // random instances, against the SATBlock without a structure on all the
 // assignments: the rows of the sub-Block and of the father are all
 // satisfied exactly when the hard clauses are, and the Objective of the
 // sub-Block add up to the MaxSAT objective
 std::srand( 4242 );
 unsigned checked = 0 , linking = 0;
 for( unsigned t = 0 ; t < 200 ; ++t ) {
  const unsigned n = 3 + std::rand() % 8;   // 3 to 10 variables
  SATBlock u;
  random_grouped( u , n , 1 + std::rand() % 4 );
  u.generate_abstract_constraints();
  u.generate_objective();
  const auto P = unsigned( *std::max_element(
		   u.get_variable_groups().begin() ,
		   u.get_variable_groups().end() ) ) + 1;

  for( int type : { SATBlock::kRelaxation , SATBlock::kDecomposition } ) {
   SATBlock b;
   load_structured( b , u , type );
   b.generate_abstract_constraints();
   b.generate_objective();
   assert( b.get_nested_Blocks().size() == P );
   for( unsigned c = 0 ; c < b.get_number_clauses() ; ++c )
    linking += b.is_linking( c );

   // the instance as it is, then after each of 3 changes, with the same
   // changes done to a copy of u
   SATBlock uc;
   uc.load( n , u.get_clauses().to_vectors() ,
	    SATBlock::v_Weight( u.get_weights() ) );
   uc.chg_costs( u.get_costs() , Block::Range( 0 , n ) );
   uc.set_variable_groups( std::vector< int >( u.get_variable_groups() ) );
   uc.generate_abstract_constraints();
   uc.generate_objective();
   for( unsigned round = 0 ; round < 4 ; ++round ) {
   if( round )
    random_change( uc , b );
   for( unsigned long mask = 0 ; mask < ( 1ul << n ) ; ++mask ) {
    set_values( uc , mask );
    set_structured_values( b , uc );

    bool rows = true;
    double obj = objective_value( b );
    assert( obj == 0 );  // the father has no terms
    for( auto sub : b.get_nested_Blocks() ) {
     auto & s = *static_cast< SATBlock * >( sub );
     rows = rows_feasible( s ) && rows;
     obj += objective_value( s );
     }
    for( auto & row : const_cast< std::vector< FRowConstraint > & >(
					    b.get_linking_constraints() ) ) {
     row.compute();
     rows = row.feasible() && rows;
     }
    assert( rows == uc.is_feasible() );
    assert( b.is_feasible() == uc.is_feasible() );
    assert( b.get_objective_value() == uc.get_objective_value() );
    if( uc.is_feasible() )
     assert( obj == uc.get_objective_value() );
    }
    }
   ++checked;
   }
  }
 std::cout << "SATBlock: both structures equal to the SATBlock on all the "
	   << "assignments of " << checked << " cases, 3 changes each ("
	   << linking << " linking clauses)" << std::endl;
 }

/*--------------------------------------------------------------------------*/

static void test_costs( void )
{
 // x0 or x1 hard, the soft clause x2 of weight 3, and the costs 2, -1, 0
 SATBlock b;
 load_string( b , "h 1 2 0\n3 3 0\n" );
 std::vector< double > c = { 2 , -1 };
 b.chg_costs( c , Block::Range( 0 , 2 ) );
 assert( ( b.get_costs() == SATBlock::v_Weight{ 2 , -1 , 0 } ) &&
	 b.has_costs() );
 b.generate_abstract_constraints();
 b.generate_objective();

 // the value of every assignment, with the MILP formulation agreeing
 for( unsigned long mask = 0 ; mask < 8 ; ++mask ) {
  set_values( b , mask );
  const bool x0 = mask & 1 , x1 = mask & 2 , x2 = mask & 4;
  const double v = ( x0 ? 2 : 0 ) + ( x1 ? -1 : 0 ) + ( x2 ? 0 : 3 );
  assert( b.get_objective_value() == v );
  assert( objective_value( b ) == v );
  }

 // a change of the Objective, as a LagBFunction does it, is a change of the
 // costs and of the weights of the soft clauses
 auto lf = static_cast< LinearFunction * >(
	     static_cast< FRealObjective * >( b.get_objective() )->get_function() );
 lf->modify_coefficient( lf->is_active( & b.get_variables()[ 2 ] ) , 5 );
 lf->modify_coefficient( lf->is_active( & b.get_violation( 1 ) ) , 7 );
 assert( ( b.get_costs() == SATBlock::v_Weight{ 2 , -1 , 5 } ) &&
	 ( b.get_weights()[ 1 ] == 7 ) );
 // and a change of the costs is one of the Objective
 std::vector< double > sc = { 4 };
 b.chg_costs( sc , Block::Subset{ 1 } );
 assert( lf->get_coefficient( lf->is_active( & b.get_variables()[ 1 ] ) ) ==
	 4 );

 // the round trips: netCDF keeps the costs, WCNF writes them as unit soft
 // clauses, the value being the same up to the constant of the negative ones
 const char * file = "SATBlock_costs.nc4";
 {
  netCDF::NcFile f( file , netCDF::NcFile::replace );
  auto g = f.addGroup( "Block" );
  b.serialize( g );
  }
 {
  netCDF::NcFile f( file , netCDF::NcFile::read );
  auto d = Block::new_Block( f.getGroup( "Block" ) );
  auto s = dynamic_cast< SATBlock * >( d );
  assert( s && ( s->get_costs() == b.get_costs() ) &&
	  ( s->get_weights() == b.get_weights() ) );
  delete d;
  }
 std::remove( file );

 std::vector< double > neg = { -3 };
 b.chg_costs( neg , Block::Range( 0 , 1 ) );
 std::ostringstream out;
 b.print( out , 'C' );
 SATBlock w;
 load_string( w , out.str() , 'W' );
 w.generate_abstract_variables();
 for( unsigned long mask = 0 ; mask < 8 ; ++mask ) {
  set_values( b , mask );
  set_values( w , mask );
  assert( b.get_objective_value() == w.get_objective_value() - 3 );
  }

 // wrong costs
 bool thrown = false;
 std::vector< double > bad = { Inf< double >() };
 try {
  b.chg_costs( bad , Block::Range( 0 , 1 ) );
  }
 catch( std::invalid_argument & ) {
  thrown = true;
  }
 assert( thrown );
 }

/*--------------------------------------------------------------------------*/

static void test_modifications( void )
{
 const auto inf = Inf< double >();

 SATBlock b;
 load_string( b , "h 1 2 0\n5 -1 0\n3 -2 0\n" );

 // the physical representation only
 std::vector< double > nw = { 1 , inf };
 b.chg_weights( nw , Block::Range( 1 , 3 ) );
 assert( ( b.get_weights() == SATBlock::v_Weight{ inf , 1 , inf } ) );
 b.add_clauses( { { 2 , -2 } , { -1 , -2 } } , { 4 , inf } );
 assert( ( b.get_number_clauses() == 5 ) &&
	 ( b.get_weights()[ 3 ] == 4 ) && b.is_hard( 4 ) );

 // with the abstract representation: the weights fix and unfix the r and
 // change the Objective, the clauses added join the dynamic groups, in
 // order, and the Objective
 b.generate_abstract_constraints();
 b.generate_objective();
 assert( ( b.get_clause_constraints().size() == 5 ) &&
	 b.get_added_clause_constraints().empty() );
 assert( ( ! b.get_violation( 1 ).is_fixed() ) &&
	 b.get_violation( 2 ).is_fixed() );
 auto obj = static_cast< const LinearFunction * >(
	     static_cast< FRealObjective * >( b.get_objective() )->get_function() );
 assert( ( obj->get_coefficient( 1 ) == 1 ) &&
	 ( obj->get_coefficient( 2 ) == 0 ) );

 std::vector< double > sw = { 2 , inf };
 b.chg_weights( sw , Block::Subset{ 2 , 1 } );  // not ordered
 assert( ( b.get_weights() ==
	   SATBlock::v_Weight{ inf , inf , 2 , 4 , inf } ) );
 assert( b.get_violation( 1 ).is_fixed() &&
	 ( ! b.get_violation( 2 ).is_fixed() ) );
 assert( ( obj->get_coefficient( 1 ) == 0 ) &&
	 ( obj->get_coefficient( 2 ) == 2 ) );

 b.add_clauses( { { 2 } , { 1 , 1 , -2 } } , { 6 , inf } );
 const auto & lc = b.get_added_clause_constraints();
 assert( ( b.get_number_clauses() == 7 ) && ( lc.size() == 2 ) );
 assert( b.get_dynamic_constraint_groups().size() == 1 );
 // "added r" and "added x"
 assert( b.get_dynamic_variable_groups().size() == 2 );
 assert( ( ! b.get_violation( 5 ).is_fixed() ) &&
	 b.get_violation( 6 ).is_fixed() );
 // the 7 r and the 2 x, the terms found by their variable
 assert( ( obj->get_num_active_var() == 9 ) &&
	 ( obj->get_coefficient( obj->is_active( & b.get_violation( 5 ) ) )
	   == 6 ) &&
	 ( obj->get_coefficient( obj->is_active( & b.get_violation( 6 ) ) )
	   == 0 ) );
 assert( static_cast< const LinearFunction * >( lc.back().get_function()
					     )->get_num_active_var() == 3 );

 // the MILP formulation still agrees with the physical representation
 for( unsigned long mask = 0 ; mask < 4 ; ++mask ) {
  set_values( b , mask );
  assert( rows_feasible( b ) == b.is_feasible() );
  assert( objective_value( b ) == b.get_violated_weight() );
  }

 // wrong input leaves the SATBlock as it was
 bool thrown = false;
 try {
  b.add_clauses( { { 1 } , { 9 } } );             // variable out of range
  }
 catch( std::invalid_argument & ) {
  thrown = true;
  }
 assert( thrown && ( b.get_number_clauses() == 7 ) && ( lc.size() == 2 ) );
 thrown = false;
 std::vector< double > bad = { -1 };
 try {
  b.chg_weights( bad , Block::Range( 0 , 1 ) );
  }
 catch( std::invalid_argument & ) {
  thrown = true;
  }
 assert( thrown && b.is_hard( 0 ) );

 // 2 variables added: their x in "added x" and in the Objective with cost
 // 0, then a clause on them and a cost, which the MILP formulation follows
 b.add_variables( 2 );
 assert( ( b.get_number_variables() == 4 ) &&
	 ( b.get_variables().size() == 2 ) &&
	 ( obj->get_num_active_var() == 11 ) &&
	 ( obj->get_coefficient( obj->is_active( & b.var( 3 ) ) ) == 0 ) );
 b.add_clauses( { { -3 , 4 } } , { 5 } );
 std::vector< double > c4 = { 7 };
 b.chg_costs( c4 , Block::Range( 3 , 4 ) );
 assert( ( b.get_costs()[ 3 ] == 7 ) &&
	 ( obj->get_coefficient( obj->is_active( & b.var( 3 ) ) ) == 7 ) );
 for( unsigned long mask = 0 ; mask < 16 ; ++mask ) {
  set_values( b , mask );
  assert( rows_feasible( b ) == b.is_feasible() );
  assert( objective_value( b ) == b.get_violated_weight() +
	  ( ( mask >> 3 ) & 1 ) * 7 );
  }
 }

/*--------------------------------------------------------------------------*/
/// what each SATBlockMod says it changes [see Modification::changes()],
/// against what the change does to the model, written down here: the costs
/// and the weights of the clauses are the Objective, a clause turning hard
/// shrinks the feasible region and one turning soft enlarges it, and adding
/// clauses shrinks it

static void test_changes( void )
{
 using M = Modification;
 const auto inf = Inf< double >();
 SATBlock b;
 load_string( b , "h 1 2 0\n5 -1 0\n3 -2 0\n" );
 FakeSolver fs;
 b.register_Solver( & fs );

 // the call issues exactly one SATBlockMod, of type t, saying it changes c
 const auto one = [ & ]( const std::function< void( void ) > & call , int t ,
			 M::ModConcern c ) {
  {
   auto lck = fs.scoped_lock_Modification_list();
   fs.get_Modification_list().clear();
   }
  call();
  std::vector< std::shared_ptr< SATBlockMod > > got;
  auto lck = fs.scoped_lock_Modification_list();
  for( auto & mod : fs.get_Modification_list() )
   if( auto sm = std::dynamic_pointer_cast< SATBlockMod >( mod ) )
    got.push_back( sm );
  fs.get_Modification_list().clear();
  lck.unlock();
  assert( got.size() == 1 );
  assert( got.front()->type() == t );
  assert( got.front()->changes() == c );
  };

 const auto obj = M::eModPhys | M::eModObj | M::eObjUp | M::eObjDown;
 const auto hard = obj | M::eModCnsSide | M::eRegnShrink;
 const auto soft = obj | M::eModCnsSide | M::eRegnGrow;

 // soft to soft, soft to hard, hard to soft, by Range and by Subset
 std::vector< double > w = { 4 };
 one( [ & ]() { b.chg_weights( w , Block::Range( 1 , 2 ) ); } ,
      SATBlockMod::eChgWeight , obj );
 w = { inf };
 one( [ & ]() { b.chg_weights( w , Block::Range( 1 , 2 ) ); } ,
      SATBlockMod::eChgWeight , hard );
 w = { 2 };
 one( [ & ]() { b.chg_weights( w , Block::Subset{ 1 } ); } ,
      SATBlockMod::eChgWeight , soft );
 // one clause turning soft and one hard: the region may do either
 w = { inf , 7 };
 one( [ & ]() { b.chg_weights( w , Block::Subset{ 2 , 0 } ); } ,
      SATBlockMod::eChgWeight , hard | soft );

 std::vector< double > c = { 3 };
 one( [ & ]() { b.chg_costs( c , Block::Range( 0 , 1 ) ); } ,
      SATBlockMod::eChgCost , obj );
 one( [ & ]() { b.add_clauses( { { 1 , -2 } } , { 6 } ); } ,
      SATBlockMod::eAddClauses , M::eModPhys | M::eModCnsSet |
                                 M::eRegnShrink );

 b.unregister_Solver( & fs );
 }

/*--------------------------------------------------------------------------*/
/// an instance of SATLIB: satisfiable, found by enumeration

static void test_satlib( void )
{
 std::ifstream in( "../data/cnf/uf20-91/uf20-07.cnf" );
 assert( in );
 SATBlock b;
 b.load( in );
 assert( ( b.get_number_variables() == 20 ) &&
	 ( b.get_number_clauses() == 91 ) );
 b.generate_abstract_variables();

 // the uf instances are satisfiable: look for a solution among the 2^20
 // assignments, on the clauses as bit masks
 std::vector< std::pair< unsigned long , unsigned long > > cl;
 for( const auto & clause : b.get_clauses() ) {
  unsigned long pos = 0 , neg = 0;
  for( auto lit : clause )
   ( lit > 0 ? pos : neg ) |= 1ul << ( std::abs( lit ) - 1 );
  cl.emplace_back( pos , neg );
  }
 unsigned long found = 1ul << 20;
 for( unsigned long mask = 0 ; mask < ( 1ul << 20 ) ; ++mask )
  if( std::all_of( cl.begin() , cl.end() , [ mask ]( const auto & c ) {
       return( ( mask & c.first ) || ( ~mask & c.second ) ); } ) ) {
   found = mask;
   break;
   }
 assert( found < ( 1ul << 20 ) );

 set_values( b , found );
 assert( b.is_feasible() );
 // flipping each variable of the solution is checked the same way
 for( unsigned int i = 0 ; i < 20 ; ++i ) {
  const unsigned long flip = found ^ ( 1ul << i );
  set_values( b , flip );
  const bool sat = std::all_of( cl.begin() , cl.end() ,
				[ flip ]( const auto & c ) {
    return( ( flip & c.first ) || ( ~flip & c.second ) ); } );
  assert( b.is_feasible() == sat );
  }
 }

/*--------------------------------------------------------------------------*/

#ifdef SATBLOCK_HAS_SATSOLVER

/// the name of the SATSolver the tests below are run with

static std::string solver_name;

/// solves b with a SATSolver registered to it, returning the status

static int solve( SATBlock & b , SATSolver * & s )
{
 if( ! s ) {
  s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
  assert( s );
  b.register_Solver( s );
  }
 return( s->compute() );
 }

/*--------------------------------------------------------------------------*/
/// the lock of the SATBlock in compute(): a write lock of another thread
/// makes it wait, one of another owner in this thread makes it return
/// kBlockLocked, one of its own identity (as lent) lets it go, and the
/// SATBlock is given back at the end

static void test_lock( void )
{
 SATBlock b;
 load_string( b , "p cnf 2 2\n1 2 0\n-1 0\n" );
 SATSolver * s = nullptr;
 assert( solve( b , s ) == Solver::kOK );

 int other = 0;  // the identity of another owner

 // a write lock of another thread: compute() waits until it is given back
 {
  std::latch held( 1 );
  std::latch release( 1 );
  std::atomic< bool > done = false;
  int status = Solver::kUnEval;
  std::thread holder( [ & ]() {
   assert( b.lock( & other ) );
   held.count_down();
   release.wait();
   b.unlock( & other );
   } );
  held.wait();
  std::thread solver( [ & ]() {
   status = s->compute();
   done = true;
   } );
  std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
  assert( ! done );
  release.count_down();
  holder.join();
  solver.join();
  assert( done && ( status == Solver::kOK ) );
  }

 // a write lock of another owner in this thread
 assert( b.lock( & other ) );
 assert( s->compute() == Solver::kBlockLocked );
 b.unlock( & other );

 // a write lock of the identity of the Solver, as lent to it
 assert( b.lock( s->id() ) );
 assert( s->compute() == Solver::kOK );
 assert( b.is_owned_by( s->id() ) );
 b.unlock( s->id() );

 // the SATBlock is free after compute()
 assert( b.lock( & other ) );
 b.unlock( & other );

 b.unregister_Solvers( true );
 }

/*--------------------------------------------------------------------------*/

static void test_solver( void )
{
 // satisfiable: the only solution is x0 = x1 = true, x2 = false
 {
  SATBlock b;
  load_string( b , "p cnf 3 4\n1 -2 0\n2 3 0\n1 -1 0\n-3 0\n" );
  SATSolver * s = nullptr;
  assert( solve( b , s ) == Solver::kOK );
  assert( ( s->get_lb() == 0 ) && ( s->get_ub() == 0 ) );
  s->get_var_solution();
  const auto & x = std::as_const( b ).get_variables();
  assert( x[ 0 ].get_value() && x[ 1 ].get_value() && ! x[ 2 ].get_value() );
  assert( b.is_feasible() );
  b.unregister_Solvers( true );
  }

 // unsatisfiable
 {
  SATBlock b;
  load_string( b , "p cnf 1 2\n1 0\n-1 0\n" );
  SATSolver * s = nullptr;
  assert( solve( b , s ) == Solver::kInfeasible );
  assert( ( s->get_lb() == Inf< Solver::OFValue >() ) &&
	  ( s->get_ub() == Inf< Solver::OFValue >() ) );
  assert( ! s->has_var_solution() );

  // relaxing the clause "not x0" makes it satisfiable: the ConstraintMod
  // makes the SATSolver give the clauses again
  b.generate_abstract_constraints();
  b.get_clause_constraint( 1 ).relax( true );
  assert( s->compute() == Solver::kOK );
  s->get_var_solution();
  assert( b.get_variables()[ 0 ].get_value() == 1 );
  b.unregister_Solvers( true );
  }

 // soft clauses are not given to the SAT solver, their weight is the ub;
 // turning one hard gives the clauses again
 {
  SATBlock b;
  load_string( b , "h 1 0\n5 -1 0\n2 2 0\n" );
  SATSolver * s = nullptr;
  assert( solve( b , s ) == Solver::kOK );
  assert( s->get_lb() == 0 );
  s->get_var_solution();
  const auto & x = std::as_const( b ).get_variables();
  assert( x[ 0 ].get_value() );
  assert( s->get_ub() == b.get_violated_weight() );
  assert( ( s->get_ub() == 5 ) || ( s->get_ub() == 7 ) );

  std::vector< double > w = { Inf< double >() };
  b.chg_weights( w , Block::Range( 1 , 2 ) );
  assert( s->compute() == Solver::kInfeasible );
  // and back to soft, now with the abstract representation
  b.generate_abstract_constraints();
  std::vector< double > w1 = { 1 };
  b.chg_weights( w1 , Block::Range( 1 , 2 ) );
  assert( s->compute() == Solver::kOK );
  b.unregister_Solvers( true );
  }

 // clauses added are given on top of those the SAT solver has
 for( bool abstract : { false , true } ) {
  SATBlock b;
  load_string( b , "p cnf 2 1\n1 2 0\n" );
  if( abstract )
   b.generate_abstract_constraints();
  SATSolver * s = nullptr;
  assert( solve( b , s ) == Solver::kOK );
  b.add_clauses( { { -1 } } );
  assert( s->compute() == Solver::kOK );
  s->get_var_solution();
  assert( ( ! b.get_variables()[ 0 ].get_value() ) &&
	  b.get_variables()[ 1 ].get_value() );
  b.add_clauses( { { -2 } , { 1 } } , { 3 , 4 } );  // soft: still SAT
  assert( s->compute() == Solver::kOK );
  assert( s->get_ub() == 7 );
  b.add_clauses( { { -2 } } );
  assert( s->compute() == Solver::kInfeasible );
  b.unregister_Solvers( true );
  }

 // assumptions: x0 or x1, with both fixed to false
 {
  SATBlock b;
  load_string( b , "p cnf 3 1\n1 2 0\n" );
  b.generate_abstract_variables();
  auto & x = b.get_variables();
  SATSolver * s = nullptr;
  x[ 0 ].set_value( false ); x[ 0 ].is_fixed( true );
  x[ 1 ].set_value( false ); x[ 1 ].is_fixed( true );
  x[ 2 ].set_value( true );  x[ 2 ].is_fixed( true );
  assert( solve( b , s ) == Solver::kInfeasible );
  assert( s->is_failed( 0 ) && s->is_failed( 1 ) && ! s->is_failed( 2 ) );
  // unfixing x1 is enough, and the assumptions hold for one compute() only
  x[ 1 ].is_fixed( false );
  assert( s->compute() == Solver::kOK );
  s->get_var_solution();
  assert( ( ! x[ 0 ].get_value() ) && x[ 1 ].get_value() &&
	  x[ 2 ].get_value() );
  b.unregister_Solvers( true );
  }
 }

/*--------------------------------------------------------------------------*/
/// OLL against the enumeration of all the assignments, on random instances

static void test_oll( void )
{
 const auto inf = Inf< double >();

 // small cases by hand: an empty soft clause, a unit core, a soft
 // tautology, and infeasible hard clauses
 {
  SATBlock b;
  load_string( b , "h 1 2 0\n3 -1 0\n4 -2 0\n2 0\n5 1 -1 0\n" );
  SATSolver * s = nullptr;
  s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
  s->set_par( SATSolver::intMaxSAT , 1 );
  b.register_Solver( s );
  assert( s->compute() == Solver::kOK );
  assert( ( s->get_lb() == 5 ) && ( s->get_ub() == 5 ) );
  s->get_var_solution();
  assert( b.get_variables()[ 0 ].get_value() &&
	  ! b.get_variables()[ 1 ].get_value() );

  // fixing x0 to false makes x1 true, which costs 4
  auto & x = b.get_variables();
  x[ 0 ].set_value( false ); x[ 0 ].is_fixed( true );
  assert( s->compute() == Solver::kOK );
  assert( ( s->get_lb() == 6 ) && ( s->get_ub() == 6 ) );
  // and fixing x1 to false too is infeasible, the two being the reason
  x[ 1 ].set_value( false ); x[ 1 ].is_fixed( true );
  assert( s->compute() == Solver::kInfeasible );
  assert( s->is_failed( 0 ) && s->is_failed( 1 ) );
  x[ 0 ].is_fixed( false ); x[ 1 ].is_fixed( false );

  // a time limit of 0 stops OLL as soon as the SAT solver looks at the
  // time, which MiniSat does after a budget of conflicts: if it stops before
  // any solution, there is none to write
  s->set_par( Solver::dblMaxTime , 0.0 );
  if( s->compute() == Solver::kStopTime )
   assert( ( s->get_ub() == Inf< Solver::OFValue >() ) ==
	   ! s->has_var_solution() );
  s->set_par( Solver::dblMaxTime , Inf< double >() );

  // the same SATSolver goes back to the hard clauses only
  s->set_par( SATSolver::intMaxSAT , 0 );
  assert( s->compute() == Solver::kOK );
  assert( s->get_lb() == 0 );
  b.unregister_Solvers( true );
  }

 // weights and costs in sevenths, whose sums are rounded: the SAT solver
 // finds the hardened assumptions unsatisfiable, which makes the best
 // solution optimal, the optimum being -13/7
 {
  SATBlock b;
  b.load( 5 , { { 1 } , { 5 , -1 } , { 5 , 4 } , { 1 , -3 } ,
		{ 2 , -4 , -1 } , { -1 , -3 } , { 4 } , { -3 } ,
		{ -3 , 1 , 4 } } ,
	  { 2 / 7.0 , 15 / 7.0 , 18 / 7.0 , 2 , inf , 12 / 7.0 , 18 / 7.0 ,
	    inf , 2 } );
  b.generate_abstract_variables();
  const std::vector< double > costs = { 6 / 7.0 , -10 / 7.0 , -1 / 7.0 ,
					4 / 7.0 , -9 / 7.0 };
  b.chg_costs( costs , Block::Range( 0 , 5 ) );
  auto s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
  s->set_par( SATSolver::intMaxSAT , 1 );
  b.register_Solver( s );
  assert( s->compute() == Solver::kOK );
  assert( std::abs( s->get_ub() + 13 / 7.0 ) < 1e-9 );
  b.unregister_Solvers( true );
  }

 // random instances: n variables, hard and soft clauses of 1 to 3 literals
 std::srand( 12345 );
 unsigned checked = 0 , infeasible = 0;
 for( unsigned t = 0 ; t < 300 ; ++t ) {
  const unsigned n = 4 + std::rand() % 9;          // 4 to 12 variables
  const unsigned m = n + std::rand() % ( 3 * n );
  SATBlock::v_Clause clauses( m );
  SATBlock::v_Weight weights( m );
  for( unsigned c = 0 ; c < m ; ++c ) {
   const unsigned len = 1 + std::rand() % 3;
   for( unsigned l = 0 ; l < len ; ++l )
    clauses[ c ].push_back( ( 1 + std::rand() % n ) *
			    ( std::rand() % 2 ? 1 : -1 ) );
   // a third hard, the others with weights 1 to 20, some of them equal
   weights[ c ] = ( std::rand() % 3 == 0 ) ? inf : 1 + std::rand() % 20;
   }
  SATBlock b;
  b.load( n , std::move( clauses ) , std::move( weights ) );
  b.generate_abstract_variables();
  // half of the instances have costs of either sign on their variables
  if( t % 2 ) {
   std::vector< double > costs( n );
   for( auto & c : costs )
    c = int( std::rand() % 21 ) - 10;
   b.chg_costs( costs , Block::Range( 0 , n ) );
   }

  // the optimum by enumeration
  double best = inf;
  for( unsigned long mask = 0 ; mask < ( 1ul << n ) ; ++mask ) {
   set_values( b , mask );
   if( b.is_feasible() )
    best = std::min( best , b.get_objective_value() );
   }

  SATSolver * s = dynamic_cast< SATSolver * >(
				       Solver::new_Solver( solver_name ) );
  s->set_par( SATSolver::intMaxSAT , 1 );
  b.register_Solver( s );
  const int status = s->compute();
  if( best == inf ) {
   assert( status == Solver::kInfeasible );
   ++infeasible;
   }
  else {
   assert( status == Solver::kOK );
   assert( ( s->get_lb() == best ) && ( s->get_ub() == best ) );
   s->get_var_solution();
   assert( b.is_feasible() && ( b.get_objective_value() == best ) );
   }
  b.unregister_Solvers( true );
  ++checked;
  }
 std::cout << solver_name << ": OLL optimal on " << checked
	   << " random instances (" << infeasible << " infeasible)"
	   << std::endl;
 }

/*--------------------------------------------------------------------------*/
/// OLL on a SATBlock with a structure, which reads the whole instance and
/// writes the solution into the x of the sub-Block

static void test_oll_structure( void )
{
 const auto inf = Inf< double >();
 std::srand( 777 );
 unsigned checked = 0;
 for( unsigned t = 0 ; t < 100 ; ++t ) {
  const unsigned n = 3 + std::rand() % 8;
  SATBlock u;
  random_grouped( u , n , 1 + std::rand() % 4 );
  u.generate_abstract_variables();
  double best = inf;
  for( unsigned long mask = 0 ; mask < ( 1ul << n ) ; ++mask ) {
   set_values( u , mask );
   if( u.is_feasible() )
    best = std::min( best , u.get_objective_value() );
   }

  const double best0 = best;
  for( int type : { SATBlock::kRelaxation , SATBlock::kDecomposition } ) {
   SATBlock b;
   load_structured( b , u , type );
   b.generate_abstract_constraints();
   best = best0;

   SATBlock uc;
   uc.load( n , u.get_clauses().to_vectors() ,
	    SATBlock::v_Weight( u.get_weights() ) );
   uc.chg_costs( u.get_costs() , Block::Range( 0 , n ) );
   uc.set_variable_groups( std::vector< int >( u.get_variable_groups() ) );
   uc.generate_abstract_variables();

   // the instance, then 3 changes, the same SATSolver reoptimizing
   auto s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
   s->set_par( SATSolver::intMaxSAT , 1 );
   b.register_Solver( s );
   for( unsigned round = 0 ; round < 4 ; ++round ) {
    if( round ) {
     random_change( uc , b );
     best = inf;
     for( unsigned long mask = 0 ; mask < ( 1ul << n ) ; ++mask ) {
      set_values( uc , mask );
      if( uc.is_feasible() )
       best = std::min( best , uc.get_objective_value() );
      }
     }
    const int status = s->compute();
    if( best == inf )
     assert( status == Solver::kInfeasible );
    else {
     assert( ( status == Solver::kOK ) && ( s->get_ub() == best ) );
     s->get_var_solution();
     assert( b.is_feasible() && ( b.get_objective_value() == best ) );
     }
    }
   b.unregister_Solvers( true );
   ++checked;
   }
  }
 std::cout << solver_name << ": OLL optimal on " << checked
	   << " random instances with a structure, 3 changes each"
	   << std::endl;
 }

/*--------------------------------------------------------------------------*/
/// the same OLL through a sequence of Modification, against the enumeration

static void test_oll_incremental( void )
{
 const auto inf = Inf< double >();

 std::srand( 54321 );
 unsigned steps = 0 , infeasible = 0;
 for( unsigned t = 0 ; t < 60 ; ++t ) {
  unsigned n = 4 + std::rand() % 7;  // 4 to 10 variables, then up to 12
  auto rnd_clause = [ & n ]( void ) {
   SATBlock::Clause cl;
   const unsigned len = 1 + std::rand() % 3;
   for( unsigned l = 0 ; l < len ; ++l )
    cl.push_back( int( 1 + std::rand() % n ) * ( std::rand() % 2 ? 1 : -1 ) );
   return( cl );
   };
  auto rnd_weight = [ inf ]( void ) {
   return( ( std::rand() % 4 == 0 ) ? inf : double( 1 + std::rand() % 20 ) );
   };

  const unsigned m = n + std::rand() % ( 2 * n );
  SATBlock::v_Clause clauses( m );
  SATBlock::v_Weight weights( m );
  for( unsigned c = 0 ; c < m ; ++c ) {
   clauses[ c ] = rnd_clause();
   weights[ c ] = rnd_weight();
   }
  SATBlock b;
  b.load( n , std::move( clauses ) , std::move( weights ) );
  b.generate_abstract_variables();

  // a third of the instances never makes a new SAT solver, the others do
  // as soon as OLL has given it more clauses than in the first compute(),
  // or more than twice as many; half of each third extracts the cores
  // weight-aware, and half of the instances that make a new SAT solver keep
  // the cores the last compute() relaxed; the hardening goes on and off in
  // turn too
  auto s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
  s->set_par( SATSolver::intMaxSAT , 1 );
  s->set_par( SATSolver::intMaxSATRestart , int( t % 3 ) );
  s->set_par( SATSolver::intMaxSATWCE , int( ( t / 3 ) % 2 ) );
  s->set_par( SATSolver::intMaxSATKeepCores , int( ( t / 6 ) % 2 ) );
  s->set_par( SATSolver::intMaxSATHarden , int( ( t / 12 ) % 2 ) );
  b.register_Solver( s );

  std::vector< int > fixed( n , -1 );  // the value of a fixed x, -1 if not
  for( unsigned step = 0 ; step < 15 ; ++step ) {
   // the first compute() on the instance as it is, then a Modification
   // before each of the others: mostly new costs, as the Lagrangian term of
   // a decomposition gives, then weights changed (a clause possibly turning
   // hard or soft), clauses added, variables added with a clause on each of
   // them, a variable fixed or all of them unfixed
   if( step > 0 )
    switch( std::rand() % 9 ) {
     case( 0 ): case( 1 ): case( 2 ): {
      std::vector< double > c( n );
      for( auto & ci : c )
       ci = int( std::rand() % 21 ) - 10;
      b.chg_costs( c , Block::Range( 0 , n ) );
      break;
      }
     case( 3 ): {
      const unsigned first = std::rand() % b.get_number_clauses();
      const unsigned k = 1 + std::rand() %
		std::min( 3u , unsigned( b.get_number_clauses() ) - first );
      std::vector< double > w( k );
      for( auto & wi : w )
       wi = rnd_weight();
      b.chg_weights( w , Block::Range( first , first + k ) );
      break;
      }
     case( 4 ): {
      SATBlock::v_Clause nc( 1 + std::rand() % 2 );
      SATBlock::v_Weight nw( nc.size() );
      for( unsigned c = 0 ; c < nc.size() ; ++c ) {
       nc[ c ] = rnd_clause();
       nw[ c ] = rnd_weight();
       }
      b.add_clauses( std::move( nc ) , std::move( nw ) );
      break;
      }
     case( 5 ): case( 6 ): {
      const unsigned i = std::rand() % n;
      fixed[ i ] = std::rand() % 2;
      b.var( i ).is_fixed( false );
      b.var( i ).set_value( fixed[ i ] );
      b.var( i ).is_fixed( true );
      break;
      }
     case( 7 ): {
      const unsigned k = std::min( 1u + std::rand() % 2 , 12u - n );
      if( k == 0 )
       break;
      b.add_variables( k );
      SATBlock::v_Clause nc;
      SATBlock::v_Weight nw;
      for( unsigned i = n ; i < n + k ; ++i ) {
       auto cl = rnd_clause();
       cl.push_back( int( i + 1 ) * ( std::rand() % 2 ? 1 : -1 ) );
       nc.push_back( std::move( cl ) );
       nw.push_back( rnd_weight() );
       }
      n += k;
      fixed.resize( n , -1 );
      b.add_clauses( std::move( nc ) , std::move( nw ) );
      break;
      }
     default:
      for( unsigned i = 0 ; i < n ; ++i ) {
       fixed[ i ] = -1;
       b.var( i ).is_fixed( false );
       }
     }

   // the optimum by enumeration, among the values of the fixed variables
   double best = inf;
   for( unsigned long mask = 0 ; mask < ( 1ul << n ) ; ++mask ) {
    bool agree = true;
    for( unsigned i = 0 ; i < n ; ++i )
     if( ( fixed[ i ] >= 0 ) && ( int( ( mask >> i ) & 1 ) != fixed[ i ] ) )
      agree = false;
    if( ! agree )
     continue;
    set_values( b , mask );
    if( b.is_feasible() )
     best = std::min( best , b.get_objective_value() );
    }

   const int status = s->compute();
   if( best == inf ) {
    assert( status == Solver::kInfeasible );
    ++infeasible;
    }
   else {
    assert( status == Solver::kOK );
    assert( ( s->get_lb() == best ) && ( s->get_ub() == best ) );
    s->get_var_solution();
    assert( b.is_feasible() && ( b.get_objective_value() == best ) );
    }
   ++steps;
   }
  b.unregister_Solvers( true );
  }
 std::cout << solver_name << ": OLL optimal through " << steps
	   << " Modification kept by the same Solver (" << infeasible
	   << " infeasible)" << std::endl;
 }

/*--------------------------------------------------------------------------*/
/// only the x generated: what can be done with them, and what cannot

static void test_x_only( void )
{
 SATBlock b;
 b.load( 3 , { { 1 , 2 } , { -1 , 3 } , { -2 , -3 } , { 2 } } ,
	 { Inf< double >() , Inf< double >() , 4 , 3 } );
 SimpleConfiguration< int > xonly( 1 );
 b.generate_abstract_variables( & xonly );
 assert( b.has_variables() && ( ! b.has_violations() ) &&
	 ( b.get_variables().size() == 3 ) );
 // a minimization with no Objective, which is what an enumeration on the
 // fixings of the x reads
 assert( b.get_objective_sense() == Objective::eMin );

 // clauses and variables can still be added, the rows and the Objective
 // cannot be generated
 b.add_variables( 1 );
 b.add_clauses( { { -4 , 1 } } , { 2 } );
 assert( ( b.get_number_variables() == 4 ) &&
	 ( b.get_number_clauses() == 5 ) );
 bool thrown = false;
 try {
  b.generate_abstract_constraints();
  }
 catch( std::logic_error & ) {
  thrown = true;
  }
 assert( thrown );
 thrown = false;
 try {
  b.generate_objective();
  }
 catch( std::logic_error & ) {
  thrown = true;
  }
 assert( thrown );

 // OLL with each x fixed in turn to each value, against the enumeration
 auto s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
 s->set_par( SATSolver::intMaxSAT , 1 );
 b.register_Solver( s );
 const auto & cl = b.get_clauses();
 const auto & w = b.get_weights();
 for( unsigned int i = 0 ; i < 4 ; ++i )
  for( int v = 0 ; v < 2 ; ++v ) {
   double best = Inf< double >();
   for( unsigned long mask = 0 ; mask < 16 ; ++mask ) {
    if( int( ( mask >> i ) & 1 ) != v )
     continue;
    double z = 0;
    bool feas = true;
    for( unsigned int c = 0 ; c < cl.size() ; ++c ) {
     const bool sat = std::any_of( cl[ c ].begin() , cl[ c ].end() ,
				   [ mask ]( int l ) {
      return( bool( ( mask >> ( std::abs( l ) - 1 ) ) & 1 ) == ( l > 0 ) );
      } );
     if( ! sat ) {
      if( b.is_hard( c ) )
       feas = false;
      else
       z += w[ c ];
      }
     }
    if( feas )
     best = std::min( best , z );
    }
   auto & x = b.var( i );
   x.set_value( v );
   x.is_fixed( true );
   const int status = s->compute();
   if( best == Inf< double >() )
    assert( status == Solver::kInfeasible );
   else {
    assert( ( status == Solver::kOK ) && ( s->get_ub() == best ) );
    s->get_var_solution();
    assert( b.is_feasible() && ( b.get_violated_weight() == best ) &&
	    ( b.var( i ).get_value() == v ) );
    }
   x.is_fixed( false );
   }
 b.unregister_Solvers( true );
 std::cout << solver_name << ": OLL optimal with the x only, each one "
	   << "fixed in turn" << std::endl;
 }

/*--------------------------------------------------------------------------*/
/// a depth-first branch and bound on the SATSolver as a RelaxationSolver,
/// returning the best value found below the current node

static void test_cadical_options( void )
{
 // a configuration and options of CaDiCaL, found by name since they are
 // parameters of CaDiCaLSATSolver alone, and the wrong ones throw
 SATBlock b;
 load_string( b , "h 1 2 0\n3 -1 0\n4 -2 0\n2 0\n5 1 -1 0\n" );
 auto s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
 const auto cfg = s->str_par_str2idx( "strCaDiCaLConfig" );
 const auto opt = s->str_par_str2idx( "strCaDiCaLOptions" );
 assert( ( s->get_str_par( opt ) == "lucky=0" ) &&
	 ( s->get_dflt_str_par( opt ) == "lucky=0" ) &&
	 s->get_str_par( cfg ).empty() );
 bool thrown = false;
 try { s->set_par( cfg , std::string( "nosuch" ) ); }
 catch( const std::invalid_argument & ) { thrown = true; }
 assert( thrown );
 for( const std::string bad : { "elim" , "elim=" , "elim=x" , "elim=1x" ,
				"nosuch=1" , "elim=0,,chrono=0" } ) {
  bool thrown = false;
  try { s->set_par( opt , std::string( bad ) ); }
  catch( const std::invalid_argument & ) { thrown = true; }
  assert( thrown );
  }
 s->set_par( cfg , std::string( "unsat" ) );
 s->set_par( opt , std::string( "elim=0,chrono=0" ) );
 assert( ( s->get_str_par( cfg ) == "unsat" ) &&
	 ( s->get_str_par( opt ) == "elim=0,chrono=0" ) );
 s->set_par( SATSolver::intMaxSAT , 1 );
 b.register_Solver( s );
 assert( s->compute() == Solver::kOK );
 assert( ( s->get_lb() == 5 ) && ( s->get_ub() == 5 ) );
 b.unregister_Solvers( true );

 std::cout << solver_name << ": a configuration and options of CaDiCaL"
	   << std::endl;
 }

/*--------------------------------------------------------------------------*/

static double dive( SATSolver * s , double incumbent , unsigned & nodes )
{
 ++nodes;
 const int status = s->compute();
 if( status == Solver::kInfeasible )
  return( incumbent );
 // with intMaxIter, kOK is the relaxation of the cores found so far: the
 // node is closed when its bound meets the incumbent
 assert( status == Solver::kOK );
 if( s->has_true_var_solution() )
  incumbent = std::min( incumbent , double( s->get_true_ub() ) );
 assert( s->get_lb() <= s->get_ub() );
 if( s->get_lb() >= incumbent )
  return( incumbent );
 for( auto chg : s->branch() ) {
  auto undo = s->apply( chg , true );
  incumbent = dive( s , incumbent , nodes );
  s->apply( undo );
  delete undo;
  delete chg;
  }
 return( incumbent );
 }

/*--------------------------------------------------------------------------*/
/// the SATBlockChange, and the SATSolver as a RelaxationSolver: a branch
/// and bound with a budget of 2 calls of the SAT solver per node against
/// the enumeration on random instances

static void test_branch( void )
{
 const auto inf = Inf< double >();

 // fix, undo, unfix, undo, and the netCDF round trip
 {
  SATBlock b;
  load_string( b , "p cnf 3 1\n1 2 3 0\n" );
  auto & x = b.get_variables();
  SATBlockChange fix( SATBlockChange::eFixX , { 0 , 2 } , { 1 , 0 } );
  auto undo = fix.apply( & b , true );
  assert( x[ 0 ].is_fixed() && ( x[ 0 ].get_value() == 1 ) &&
	  ( ! x[ 1 ].is_fixed() ) &&
	  x[ 2 ].is_fixed() && ( x[ 2 ].get_value() == 0 ) );
  bool threw = false;  // already fixed: the undo could not tell it
  try { fix.apply( & b ); } catch( std::invalid_argument & ) { threw = true; }
  assert( threw );
  auto redo = undo->apply( & b , true );
  assert( ( ! x[ 0 ].is_fixed() ) && ( ! x[ 2 ].is_fixed() ) );
  // the undo of an unfixing fixes back at the old values
  assert( dynamic_cast< SATBlockChange * >( redo )->type() ==
	  SATBlockChange::eFixX );
  delete redo->apply( & b );
  assert( x[ 0 ].is_fixed() && ( x[ 0 ].get_value() == 1 ) &&
	  x[ 2 ].is_fixed() && ( x[ 2 ].get_value() == 0 ) );
  delete undo;
  delete redo;

  const auto file = std::filesystem::temp_directory_path() /
		    "SATBlockChange_test.nc4";
  fix.serialize( file.string() );
  {  // closed before it is removed, which Windows refuses on an open file
   netCDF::NcFile f( file.string() , netCDF::NcFile::read );
   auto back = Change::new_Change( f.getGroup( "Change_0" ) );
   auto sback = dynamic_cast< SATBlockChange * >( back );
   assert( sback && ( sback->type() == SATBlockChange::eFixX ) &&
	   ( sback->nms() == Block::Subset{ 0 , 2 } ) &&
	   ( sback->values() == std::vector< double >{ 1 , 0 } ) );
   delete back;
   }
  std::filesystem::remove( file );
  }

 std::srand( 2718 );
 unsigned checked = 0 , branched = 0 , nodes = 0;
 for( unsigned t = 0 ; t < 100 ; ++t ) {
  const unsigned n = 4 + std::rand() % 7;          // 4 to 10 variables
  const unsigned m = n + std::rand() % ( 3 * n );
  SATBlock::v_Clause clauses( m );
  SATBlock::v_Weight weights( m );
  for( unsigned c = 0 ; c < m ; ++c ) {
   const unsigned len = 1 + std::rand() % 3;
   for( unsigned l = 0 ; l < len ; ++l )
    clauses[ c ].push_back( int( 1 + std::rand() % n ) *
			    ( std::rand() % 2 ? 1 : -1 ) );
   weights[ c ] = ( std::rand() % 4 == 0 ) ? inf : 1 + std::rand() % 20;
   }
  SATBlock b;
  b.load( n , std::move( clauses ) , std::move( weights ) );
  b.generate_abstract_variables();
  if( t % 2 ) {
   std::vector< double > costs( n );
   for( auto & c : costs )
    c = int( std::rand() % 21 ) - 10;
   b.chg_costs( costs , Block::Range( 0 , n ) );
   }

  double best = inf;
  for( unsigned long mask = 0 ; mask < ( 1ul << n ) ; ++mask ) {
   set_values( b , mask );
   if( b.is_feasible() )
    best = std::min( best , b.get_objective_value() );
   }

  auto s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
  s->set_par( SATSolver::intMaxSAT , 1 );
  s->set_par( Solver::intMaxIter , 2 );
  b.register_Solver( s );
  unsigned here = 0;
  const double found = dive( s , inf , here );
  assert( found == best );
  for( auto & xi : b.get_variables() )  // the undos have unfixed them all
   assert( ! xi.is_fixed() );
  nodes += here;
  if( here > 1 )
   ++branched;
  b.unregister_Solvers( true );
  ++checked;
  }
 std::cout << solver_name << ": branch and bound optimal on " << checked
	   << " random instances, " << branched << " of them branched, "
	   << nodes << " nodes" << std::endl;
 }

/*--------------------------------------------------------------------------*/
/// OLL on the instances of the MaxSAT Evaluation whose optimum is known: the
/// optimum if it finishes, bounds around it if the time limit stops it

static void test_oll_mse( void )
{
 std::ifstream opt( "../data/wcnf/mse24-small/optima.txt" );
 assert( opt );
 unsigned optimal = 0 , stopped = 0 , wce_optimal = 0 , hard_optimal = 0;
 std::string line;
 while( std::getline( opt , line ) ) {
  if( line.empty() || ( line[ 0 ] == '#' ) )
   continue;
  std::istringstream ls( line );
  std::string name;
  double z;
  ls >> name >> z;

  std::ifstream in( "../data/wcnf/mse24-small/" + name );
  assert( in );
  SATBlock b;
  b.load( in , 'W' );
  // the cores extracted as they come without and with the hardening, then
  // weight-aware
  for( int wce = 0 ; wce < 3 ; ++wce ) {
   auto s = dynamic_cast< SATSolver * >( Solver::new_Solver( solver_name ) );
   s->set_par( SATSolver::intMaxSAT , 1 );
   s->set_par( SATSolver::intMaxSATWCE , int( wce == 1 ) );
   s->set_par( SATSolver::intMaxSATHarden , int( wce == 2 ) );
   s->set_par( Solver::dblMaxTime , 2.0 );
   b.register_Solver( s );
   const int status = s->compute();
   if( status == Solver::kOK ) {
    assert( ( s->get_lb() == z ) && ( s->get_ub() == z ) );
    s->get_var_solution();
    assert( b.is_feasible() && ( b.get_violated_weight() == z ) );
    ++( wce == 2 ? hard_optimal : ( wce ? wce_optimal : optimal ) );
    }
   else {
    assert( status == Solver::kStopTime );
    assert( ( s->get_lb() <= z ) && ( z <= s->get_ub() ) );
    if( ! wce )
     ++stopped;
    }
   b.unregister_Solvers( true );
   }
  }
 std::cout << solver_name << ": OLL optimal on " << optimal
	   << " MaxSAT Evaluation instances, stopped by the time on "
	   << stopped << ", with WCE optimal on " << wce_optimal
	   << ", hardening " << hard_optimal << std::endl;
 }

/*--------------------------------------------------------------------------*/
/// the SATLIB families whose satisfiability is known by their name

static void test_solver_satlib( void )
{
 namespace fs = std::filesystem;
 struct Family { const char * dir; unsigned n; };
 const Family families[] = { { "uf50-218" , 50 } , { "uuf50-218" , 50 } ,
			     { "uf100-430" , 20 } , { "uuf100-430" , 20 } ,
			     { "uf250-1065" , 2 } , { "uuf250-1065" , 2 } ,
			     { "aim" , 72 } };
 unsigned solved = 0;
 for( const auto & fam : families ) {
  std::vector< fs::path > files;
  for( const auto & e : fs::directory_iterator( std::string(
					 "../data/cnf/" ) + fam.dir ) )
   files.push_back( e.path() );
  std::sort( files.begin() , files.end() );
  if( files.size() > fam.n )
   files.resize( fam.n );

  for( const auto & f : files ) {
   const std::string name = f.filename().string();
   const bool expect_sat = ( name.rfind( "uuf" , 0 ) != 0 ) &&
			   ( name.find( "-no-" ) == std::string::npos );
   std::ifstream in( f );
   SATBlock b;
   b.load( in );
   SATSolver * s = nullptr;
   const int status = solve( b , s );
   if( expect_sat ) {
    assert( status == Solver::kOK );
    s->get_var_solution();
    assert( b.is_feasible() );
    }
   else
    assert( status == Solver::kInfeasible );
   b.unregister_Solvers( true );
   ++solved;
   }
  }
 std::cout << solver_name << ": " << solved
	   << " SATLIB instances as expected" << std::endl;
 }

#endif

/*--------------------------------------------------------------------------*/
/*-------------------------------- main() ----------------------------------*/
/*--------------------------------------------------------------------------*/

int main( int argc , char ** argv )
{
 test_factory();
 test_load();
 test_load_wcnf();
 test_abstract();
 test_soft();
 test_solution();
 test_round_trips();
 test_modifications();
 test_changes();
 test_costs();
 test_structure();
 test_satlib();
#ifdef SATBLOCK_HAS_CADICAL
 solver_name = "CaDiCaLSATSolver";
 test_cadical_options();
 test_solver();
 test_lock();
 test_oll();
 test_oll_structure();
 test_oll_incremental();
 test_x_only();
 test_branch();
 test_oll_mse();
 test_solver_satlib();
#endif
#ifdef SATBLOCK_HAS_MINISAT
 solver_name = "MiniSATSolver";
 test_solver();
 test_lock();
 test_oll();
 test_oll_structure();
 test_oll_incremental();
 test_x_only();
 test_branch();
 test_oll_mse();
 test_solver_satlib();
#endif

 std::cout << "SATBlock: all tests passed" << std::endl;

 return( 0 );
 }

/*--------------------------------------------------------------------------*/
/*---------------------------- End File test.cpp ---------------------------*/
/*--------------------------------------------------------------------------*/
