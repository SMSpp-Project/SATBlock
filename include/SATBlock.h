/*--------------------------------------------------------------------------*/
/*---------------------------- File SATBlock.h -----------------------------*/
/*--------------------------------------------------------------------------*/
/** @file
 * Header file for the *concrete* class SATBlock, which implements the
 * Block concept [see Block.h] for the satisfiability problems of the
 * propositional logic, i.e., finding values of a set of Boolean variables
 * satisfying a set of clauses, and for their weighted (partial) MaxSAT
 * version, where some clauses are soft and have a weight. Also the
 * Modification classes of the SATBlock are here.
 *
 * \author Donato Meoli \n
 *         Dipartimento di Informatica \n
 *         Universita' di Pisa \n
 *
 * \copyright &copy; by Donato Meoli
 */
/*--------------------------------------------------------------------------*/
/*----------------------------- DEFINITIONS --------------------------------*/
/*--------------------------------------------------------------------------*/

#ifndef __SATBlock
 #define __SATBlock
                      /* self-identification: #endif at the end of the file */

/*--------------------------------------------------------------------------*/
/*------------------------------ INCLUDES ----------------------------------*/
/*--------------------------------------------------------------------------*/

#include <list>
#include <span>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "Block.h"
#include "Change.h"
#include "ColVariable.h"
#include "FRealObjective.h"
#include "FRowConstraint.h"

/*--------------------------------------------------------------------------*/
/*------------------------------ NAMESPACE ---------------------------------*/
/*--------------------------------------------------------------------------*/

/// namespace for the Structured Modeling System++ (SMS++)
namespace SMSpp_di_unipi_it
{
/*--------------------------------------------------------------------------*/
/*-------------------------------- CLASSES ---------------------------------*/
/*--------------------------------------------------------------------------*/
/** @defgroup SATBlock_CLASSES Classes in SATBlock.h
 *  @{ */

/*--------------------------------------------------------------------------*/
/*----------------------------- CLASS SATBlock -----------------------------*/
/*--------------------------------------------------------------------------*/
/// implementation of the Block concept for the satisfiability problems
/** The SATBlock class implements the Block concept [see Block.h] for the
 * satisfiability problems of the propositional logic: given n Boolean
 * variables x_0, ..., x_{n - 1} and m clauses, each clause being the
 * disjunction of a number of literals, i.e., of variables either as they
 * are or negated, find values of the variables that satisfy all the
 * clauses, i.e., such that each clause has at least one true literal.
 *
 * Each clause has a weight: a clause of infinite weight is *hard*, i.e., it
 * has to be satisfied, while one of finite (non-negative) weight is *soft*,
 * i.e., it may be violated at the cost of its weight. Each variable may also
 * have a *cost* c_i, of any sign, paid if it is true. When all the clauses
 * are hard and there are no costs this is the satisfiability problem;
 * otherwise it is the weighted partial MaxSAT problem, i.e., finding values
 * of the variables satisfying all the hard clauses and minimizing the sum of
 * the weights of the violated soft ones plus that of the costs of the true
 * variables. The costs are what the Lagrangian terms of a decomposition
 * become, a unit soft clause being the same as a cost of the other sign.
 *
 * The "physical representation" of the SATBlock is the number n of the
 * variables, the clauses, each one a sequence of int in the DIMACS
 * convention (the literal i + 1 is x_i, the literal - ( i + 1 ) is its
 * negation), stored one after the other [see Clauses], the weights of the
 * clauses and the costs of the variables. A
 * literal appears at most once
 * in a clause, and a clause may be a tautology, i.e., hold both a variable
 * and its negation, in which case it is always satisfied; the empty clause
 * is never satisfied.
 *
 * The "abstract representation" is the MILP formulation of the problem:
 *
 * - one binary ColVariable x_i per variable, the value 1 being true, in the
 *   static group "x";
 *
 * - one binary ColVariable r_c per clause c, 1 if the clause is violated,
 *   fixed to 0 if the clause is hard, in the static group "r";
 *
 * - one FRowConstraint per clause c, with P_c and N_c the indices of the
 *   variables that are in c as they are and negated,
 *
 *   \f[ \sum_{i \in P_c} x_i - \sum_{i \in N_c} x_i + r_c \geq 1 - |N_c| \f]
 *
 *   in the static group "clauses", a tautology being the row r_c \f$\geq\f$
 *   -INF, always satisfied;
 *
 * - the FRealObjective \f$\min \sum_c w_c r_c + \sum_i c_i x_i\f$, w_c
 *   being the weight of the soft clause c and 0 for a hard one, with the
 *   terms of the r first and those of the x after them.
 *
 * A change of the coefficients of the Objective, such as the one of a
 * LagBFunction writing there its Lagrangian term, is a change of the costs
 * and of the weights, which the SATBlock brings into its physical
 * representation [see add_Modification()].
 *
 * The x of the variables added after the abstract representation has been
 * generated [see add_variables()] are in the dynamic group "added x", and
 * the r_c and the rows of the clauses added after it [see add_clauses()]
 * are in the dynamic
 * groups "added r" and "added clauses", in the order they are added. The
 * :MILPSolver, and the decompositions such as the Lagrangian one, then work
 * on a SATBlock as they are; the SAT solvers [see SATSolver.h] read instead
 * the physical representation.
 *
 * The variables may be dealt out to groups, which is part of the physical
 * representation [see set_variable_groups()]: the groups are what the
 * structure of the SATBlock is made of [see set_structure()], with one
 * sub-SATBlock per group and, in the father, the rows that tie them, which a
 * Lagrangian decomposition dualizes. The physical representation of the
 * father is still the whole instance, so that a SAT solver reads it as it
 * is, while the x and the r are those of the sub-SATBlock [see var()].
 *
 * A clause may be switched off and on again, which is what a clause that
 * holds in some scenarios and not in others needs [see chg_active()]: a
 * clause that is off behaves as a soft clause of weight 0, whatever its
 * weight, which is kept and comes back when the clause is switched on. The
 * weight of a clause is then the one chg_weights() gives it, and its
 * *effective* weight is that weight if the clause is on and 0 if it is off;
 * get_weights( void ), is_hard() and the abstract representation are about
 * the effective weights, and so are the SAT solvers.
 *
 * The methods that change the weights, the costs and the clauses that are on
 * are registered in the methods factory of Block as "SATBlock::chg_weights",
 * "SATBlock::chg_costs" and "SATBlock::chg_active", and the getters that
 * mirror them as "SATBlock::get_weights", "SATBlock::get_costs" and
 * "SATBlock::get_active" [see static_initialization()], so that, e.g., a
 * StochasticBlock can apply a scenario to a SATBlock through its
 * SimpleDataMapping.
 *
 * A SATBlock can be load()-ed from the DIMACS CNF and WCNF formats, and
 * deserialize() and serialize() it out of and into a netCDF group [see
 * serialize()]. */

class SATBlock : public Block
{
/*----------------------- PUBLIC PART OF THE CLASS -------------------------*/

 public:

/*------------------------------ PUBLIC TYPES ------------------------------*/

 /// a clause: its literals in the DIMACS convention
 using Clause = std::vector< int >;

 using v_Clause = std::vector< Clause >;  ///< a vector of Clause

 using c_v_Clause = const v_Clause;       ///< a const vector of Clause

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// the clauses of a SATBlock, their literals one after the other
 /** The clauses of a SATBlock, stored as a single vector of the literals of
  * all of them, one clause after the other, and the index where each one
  * starts in it, which takes a fraction of the memory of a std::vector per
  * clause; the i-th clause is a std::span of its literals, and the
  * Clauses can be scanned as a vector of them. */

 class Clauses {
  public:
  /// a clause: the span of its literals
  using value_type = std::span< const int >;

  /// an iterator over the clauses, each one a span of its literals
  class const_iterator {
   public:
   using iterator_category = std::random_access_iterator_tag;
   using value_type = std::span< const int >;
   using difference_type = std::ptrdiff_t;
   using pointer = void;
   using reference = value_type;

   const_iterator( const Clauses * c = nullptr , std::size_t i = 0 )
    : f_c( c ) , f_i( i ) {}
   value_type operator*( void ) const { return( ( *f_c )[ f_i ] ); }
   const_iterator & operator++( void ) { ++f_i; return( *this ); }
   const_iterator operator++( int ) { auto t = *this; ++f_i; return( t ); }
   const_iterator & operator--( void ) { --f_i; return( *this ); }
   const_iterator & operator+=( difference_type d ) {
    f_i += d;
    return( *this );
    }
   const_iterator operator+( difference_type d ) const {
    return( const_iterator( f_c ,
			    std::size_t( difference_type( f_i ) + d ) ) );
    }
   difference_type operator-( const const_iterator & o ) const {
    return( difference_type( f_i ) - difference_type( o.f_i ) );
    }
   bool operator==( const const_iterator & o ) const {
    return( f_i == o.f_i );
    }
   bool operator!=( const const_iterator & o ) const {
    return( f_i != o.f_i );
    }

   private:
   const Clauses * f_c;  ///< the clauses
   std::size_t f_i;      ///< the index of the clause
   };

  /// returns the number of clauses
  [[nodiscard]] std::size_t size( void ) const {
   return( v_start.size() - 1 );
   }

  /// returns true if there is no clause
  [[nodiscard]] bool empty( void ) const { return( size() == 0 ); }

  /// returns the i-th clause, the span of its literals
  [[nodiscard]] value_type operator[]( std::size_t i ) const {
   return( value_type( v_lits.data() + v_start[ i ] ,
		       v_start[ i + 1 ] - v_start[ i ] ) );
   }

  /// the first clause
  [[nodiscard]] const_iterator begin( void ) const {
   return( const_iterator( this , 0 ) );
   }

  /// one past the last clause
  [[nodiscard]] const_iterator end( void ) const {
   return( const_iterator( this , size() ) );
   }

  /// returns true if the clauses are the same, in the same order
  [[nodiscard]] bool operator==( const Clauses & o ) const {
   return( ( v_lits == o.v_lits ) && ( v_start == o.v_start ) );
   }

  /// returns a copy of the clauses as a vector of vectors
  [[nodiscard]] v_Clause to_vectors( void ) const {
   v_Clause v;
   v.reserve( size() );
   for( const auto c : *this )
    v.emplace_back( c.begin() , c.end() );
   return( v );
   }

  /// returns the literals of all the clauses, one clause after the other
  [[nodiscard]] const std::vector< int > & literals( void ) const {
   return( v_lits );
   }

  /// returns where each clause starts in literals(), and then its size
  [[nodiscard]] const std::vector< std::size_t > & starts( void ) const {
   return( v_start );
   }

  /// adds a clause after the existing ones
  void push_back( std::span< const int > c ) {
   v_lits.insert( v_lits.end() , c.begin() , c.end() );
   v_start.push_back( v_lits.size() );
   }

  /// keeps the first m clauses only
  void truncate( std::size_t m ) {
   v_lits.resize( v_start[ m ] );
   v_start.resize( m + 1 );
   }

  /// removes all the clauses, and frees their memory
  void clear( void ) {
   std::vector< int >().swap( v_lits );
   std::vector< std::size_t >( 1 , 0 ).swap( v_start );
   }

  private:
  std::vector< int > v_lits;                    ///< the literals
  std::vector< std::size_t > v_start = { 0 };   ///< where each clause starts
  };

 using v_Weight = std::vector< double >;  ///< the weights of the clauses

 using c_v_Weight = const v_Weight;       ///< a const vector of weights

/*--------------------------------------------------------------------------*/
 /// the structures the SATBlock can be given out of its groups
 /** The structures the SATBlock can be given out of the groups of its
  * variables [see set_structure()]: a clause whose variables are all in one
  * group belongs to that group, the others *link* the groups, and the two
  * structures differ in where the linking clauses go. */

 enum structure_type {
  kNoStructure = 0 ,  ///< no sub-Block, the SATBlock holds everything
  kRelaxation = 1 ,   ///< the linking clauses are rows of the father
  kDecomposition = 2  ///< each linking clause goes to a group, with copies
  };

/*------------------------------ CONSTRUCTOR -------------------------------*/
 /// constructor of SATBlock, taking a pointer to the father Block
 /** Constructor of SATBlock. It accepts a pointer to the father Block
  * (defaulting to nullptr, both because the root Block has no father and so
  * that this can also be used as the void constructor required by the Block
  * factory). The SATBlock is empty: no variable and no clause. */

 explicit SATBlock( Block * father = nullptr )
  : Block( father ) , f_n_var( 0 ) , f_structure( kNoStructure ) , AR( 0 )
 {}

/*------------------------------- DESTRUCTOR -------------------------------*/
 /// destructor of SATBlock

 ~SATBlock() override { guts_of_destructor(); }

/*------------------------- OTHER INITIALIZATIONS --------------------------*/
 /// loads the SATBlock out of the given variables, clauses and weights
 /** Loads the SATBlock out of the number \p n_var of variables, of the
  * clauses in \p clauses, each one a vector of literals in the DIMACS
  * convention, and of their weights in \p weights, replacing whatever the
  * SATBlock held. If \p weights is empty all the clauses are hard, otherwise
  * it must have one weight per clause, +INF for a hard clause and a finite
  * non-negative value for a soft one. A literal that appears more than once
  * in a clause is kept once; an exception is thrown if a literal is 0 or
  * refers to a variable larger than \p n_var, or if a weight is wrong. */

 void load( unsigned int n_var , v_Clause && clauses ,
	    v_Weight && weights = {} );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// loads the SATBlock out of an istream in the DIMACS CNF or WCNF format
 /** Loads the SATBlock out of an istream in the format \p frmt: 'D' for the
  * DIMACS CNF format, 'W' for the WCNF one of MaxSAT, and 0 for either,
  * told apart by what the file holds. In both, comment lines begin with 'c',
  * and a clause is a sequence of non-zero literals ended by a 0.
  *
  * - DIMACS CNF: the line "p cnf <n> <m>" gives the number of variables and
  *   of clauses, and then come the m clauses, all hard, each possibly
  *   spanning several lines. Reading stops after the m-th clause, or at a
  *   line beginning with '%', which ends the instances of the SATLIB
  *   collection; an exception is thrown if fewer than m clauses are found.
  *
  * - WCNF up to 2021: the line "p wcnf <n> <m> [<top>]" is followed by the
  *   m clauses, each on a line of its own beginning with its weight; a
  *   clause whose weight is at least top is hard, and without top all the
  *   clauses are soft.
  *
  * - WCNF from 2022: there is no "p" line, and each clause is on a line of
  *   its own beginning with "h" if it is hard and with its weight if it is
  *   soft; the number of variables is the largest one in the clauses.
  *
  * The weights are read as double, hence integer weights larger than
  * 2^53 are not represented exactly. */

 void load( std::istream & input , char frmt = 0 ) override;

 using Block::load;  ///< the load() from a file name

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// extends Block::deserialize( netCDF::NcGroup )
 /** Extends Block::deserialize( netCDF::NcGroup ) to the format of
  * SATBlock [see serialize()]. */

 void deserialize( const netCDF::NcGroup & group ) override;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// sets the groups of the variables, part of the physical representation
 /** Sets the group of each variable, \p groups having one non-negative
  * entry per variable, or none to say that there are no groups; the groups
  * are numbered from 0 to the largest entry, and a group may be empty. The
  * groups are what set_structure() builds the sub-Block out of, hence they
  * can only be changed as long as the SATBlock has no structure. */

 void set_variable_groups( std::vector< int > && groups );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// sets the structure of the SATBlock out of the groups of its variables
 /** Sets the structure of the SATBlock, given by the int value of \p strc if
  * it is a SimpleConfiguration< int >, or, if \p strc is nullptr, of the
  * f_structure_Configuration of the BlockConfig; if neither is there, the
  * structure is left as it is. The values are those of structure_type, and
  * a structure other than kNoStructure needs the groups of the variables
  * [see set_variable_groups()]. With a structure there is one sub-SATBlock
  * per group, holding the variables of the group, with their costs, and the
  * clauses of the group, with their weights; a clause is *linking* if its
  * variables are in more than one group, and then:
  *
  * - kRelaxation: the linking clause is a row of the father, the same as in
  *   the abstract representation of a SATBlock [see the class], over the x of
  *   the sub-Block; the r of a soft linking clause is a variable of its own of
  *   the sub-Block of the group of its first literal, with the weight of the
  *   clause as cost and in no clause of the sub-Block. A Lagrangian
  *   relaxation of the rows of the father relaxes these clauses.
  *
  * - kDecomposition: the linking clause goes to the group having most of its
  *   variables (the smallest one in a tie), whose sub-Block gets a copy of
  *   each variable of another group in it, with cost 0; the rows of the
  *   father are the equalities between each copy and its original. A
  *   Lagrangian relaxation of these is the Lagrangian decomposition, whose
  *   bound is the optimum over the intersection of the convex hulls of the
  *   sub-Block, hence at least as good as the one of kRelaxation.
  *
  * A tautology goes to the group of its first literal, as the clause made of
  * that literal and its negation. The father has no Variable and an
  * Objective with no terms, all of them being in the sub-Block.
  *
  * The structure can be changed as long as the abstract representation has
  * not been generated, the sub-Block being thrown away and built anew; after
  * that it throws exception. The changes of the physical representation of
  * a SATBlock with a structure are brought into its sub-Block, save those
  * that would change the structure itself [see chg_weights() and
  * add_clauses()]. */

 void set_structure( Configuration * strc = nullptr ) override;

/*--------------------- Methods for handling Variable ----------------------*/
 /// generates the ColVariable x and r of the SATBlock
 /** Generates the ColVariable x and r of the SATBlock. With \p stvv (or,
  * if it is nullptr, the f_static_variables_Configuration of the
  * BlockConfig, if any) a SimpleConfiguration< int > of value 1, only the x
  * are generated, which is all that is needed to fix them, e.g., by an
  * incremental interface that takes assumptions; the rows of the clauses and
  * the Objective then cannot be generated (std::logic_error), nor can a
  * SATBlock with a structure have the x only. */

 void generate_abstract_variables( Configuration * stvv = nullptr ) override;

/*-------------------- Methods for handling Constraint ---------------------*/
 /// generates the FRowConstraint of the SATBlock, one per clause
 /** Generates the FRowConstraint of the SATBlock, one per clause, also
  * generating the ColVariable if they are not there yet. */

 void generate_abstract_constraints( Configuration * stcc = nullptr )
  override;

/*--------------------- Methods for handling Objective ---------------------*/
 /// generates the Objective, the weight of the violated soft clauses

 void generate_objective( Configuration * objc = nullptr ) override;

/*------------------ Methods for reading the data of the SATBlock ----------*/
 /// the sense of the Objective, which is minimization
 /** The weighted MaxSAT is a minimization, whatever of the abstract
  * representation has been generated (e.g., only the x, which have no
  * Objective). */

 [[nodiscard]] int get_objective_sense( void ) const override {
  return( Objective::eMin );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the number of variables

 [[nodiscard]] unsigned int get_number_variables( void ) const {
  return( f_n_var );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the number of clauses

 [[nodiscard]] unsigned int get_number_clauses( void ) const {
  return( v_clauses.size() );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the clauses, in the DIMACS convention [see Clauses]

 [[nodiscard]] const Clauses & get_clauses( void ) const {
  return( v_clauses );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the effective weights of the clauses, +INF for the hard ones
 /** Returns the effective weights of the clauses, i.e., +INF for the hard
  * ones and 0 for those that are off [see chg_active()]; the weights that
  * chg_weights() has given to the clauses that are off are read by
  * get_weights( MF_dbl_msp , Range ). */

 [[nodiscard]] c_v_Weight & get_weights( void ) const { return( v_weights ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if the i-th clause is on [see chg_active()]

 [[nodiscard]] bool is_active( unsigned int i ) const {
  return( v_active.empty() || v_active[ i ] );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if the i-th clause is hard, i.e., on and of weight +INF

 [[nodiscard]] bool is_hard( unsigned int i ) const {
  return( v_weights[ i ] == Inf< double >() );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if all the clauses are hard

 [[nodiscard]] bool all_hard( void ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the costs of the variables, 0 if they have none

 [[nodiscard]] c_v_Weight & get_costs( void ) const { return( v_costs ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the groups of the variables, empty if there are none

 [[nodiscard]] const std::vector< int > & get_variable_groups( void ) const {
  return( v_group );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the structure of the SATBlock, a structure_type value

 [[nodiscard]] int get_structure_type( void ) const { return( f_structure ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if the i-th clause links groups in the current structure

 [[nodiscard]] bool is_linking( unsigned int i ) const {
  return( ( f_structure != kNoStructure ) && v_clause_linking[ i ] );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if some variable has a nonzero cost

 [[nodiscard]] bool has_costs( void ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if the i-th clause holds both a variable and its negation

 [[nodiscard]] bool is_tautology( unsigned int i ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if the ColVariable x have been generated

 [[nodiscard]] bool has_variables( void ) const { return( AR & HasVar ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if the ColVariable r have been generated
 /** Returns true if the ColVariable r have been generated, which they are
  * with the x unless only the x have been asked for [see
  * generate_abstract_variables()]. */

 [[nodiscard]] bool has_violations( void ) const {
  return( ( AR & HasVar ) && ( ! f_x_only ) );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the ColVariable x of the i-th variable, which must exist
 /** Returns the ColVariable x of the i-th variable, which is one of the
  * SATBlock without a structure and one of a sub-Block with a structure [see
  * set_structure()]; the ColVariable must have been generated. */

 [[nodiscard]] ColVariable & var( unsigned int i );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the ColVariable x of the i-th variable, which must exist

 [[nodiscard]] const ColVariable & var( unsigned int i ) const {
  return( const_cast< SATBlock * >( this )->var( i ) );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the static ColVariable x, empty if not generated yet
 /** Returns the static ColVariable x of the SATBlock, empty if they have
  * not been generated yet and with a structure, the x being then those of
  * the sub-Block; those of the variables added after they have been
  * generated are not there [see add_variables() and var()]. */

 [[nodiscard]] const std::vector< ColVariable > & get_variables( void ) const {
  return( v_x );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the static ColVariable x, e.g., to fix some of them

 [[nodiscard]] std::vector< ColVariable > & get_variables( void ) {
  return( v_x );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the ColVariable r of the clause i, which must exist
 /** Returns the ColVariable r of the clause i, which is one of a sub-Block
  * with a structure; a hard linking clause of the kRelaxation structure has
  * none, and an exception is thrown. */

 [[nodiscard]] const ColVariable & get_violation( unsigned int i ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the ColVariable r of the clause i, whose value a Solver writes

 [[nodiscard]] ColVariable & get_violation( unsigned int i ) {
  return( violation( i ) );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the FRowConstraint of the clause i, which must exist
 /** Returns the FRowConstraint of the clause i, which is one of a sub-Block
  * with a structure, except for a linking clause of the kRelaxation
  * structure, whose row is one of the father. */

 [[nodiscard]] FRowConstraint & get_clause_constraint( unsigned int i );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the static FRowConstraint of the clauses, empty if not there

 [[nodiscard]] const std::vector< FRowConstraint > & get_clause_constraints(
						       void ) const {
  return( v_c );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the rows of the father that tie the sub-Block, if any
 /** Returns the rows of the father that tie the sub-Block [see
  * set_structure()], empty without a structure or if the Constraint have not
  * been generated: with kRelaxation those of the linking clauses, in their
  * order, and with kDecomposition the equalities, each one having the copy
  * with coefficient 1 and the original with coefficient -1. */

 [[nodiscard]] const std::vector< FRowConstraint > &
  get_linking_constraints( void ) const { return( v_link_c ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the dynamic FRowConstraint, those of the clauses added later

 [[nodiscard]] const std::list< FRowConstraint > &
  get_added_clause_constraints( void ) const { return( l_c ); }

/*--------------------------------------------------------------------------*/
/*------------- Methods for checking the state of the SATBlock -------------*/
 /// returns true if any part of the abstract representation is there

 bool anyone_there( void ) const override
 {
  return( AR ? true : Block::anyone_there() );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns true if the values of the ColVariable satisfy the clauses
 /** Returns true if the current values of the ColVariable x, true when
  * larger than 1/2, satisfy all the hard clauses; with \p useabstract, and
  * the ColVariable r generated [see has_violations()], also each soft clause
  * that the x violate must have its r larger than 1/2, as the row of the
  * clause in the abstract representation requires, so that a point whose r
  * do not follow its x (e.g., one read before soft clauses were added, with
  * their new r at 0) is not feasible there. The ColVariable must have been
  * generated, otherwise an exception is thrown. */

 bool is_feasible( bool useabstract = false ,
		   Configuration * fsbc = nullptr ) override;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the sum of the weights of the soft clauses violated
 /** Returns the sum of the weights of the soft clauses that the current
  * values of the ColVariable x violate, i.e., the value of the MaxSAT
  * objective, the hard clauses being left out whether they are satisfied or
  * not [see is_feasible()]; the ColVariable must have been generated,
  * otherwise an exception is thrown. */

 [[nodiscard]] double get_violated_weight( void ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the value of the MaxSAT objective at the values of the x
 /** Returns the value of the MaxSAT objective at the current values of the
  * ColVariable x, i.e., get_violated_weight() plus the costs of the true
  * variables; the ColVariable must have been generated, otherwise an
  * exception is thrown. */

 [[nodiscard]] double get_objective_value( void ) const;

/*------------------------ Methods for the Solution ------------------------*/
 /// returns a ColVariableSolution of the SATBlock
 /** Returns a ColVariableSolution [see ColVariableSolution.h] of the
  * SATBlock, which has read() the current values of its ColVariable unless
  * \p emptys is true. */

 Solution * get_Solution( Configuration * solc = nullptr ,
			  bool emptys = true ) override;

/*-------------------------- Methods for printing --------------------------*/
 /// prints the SATBlock on an ostream with the given verbosity
 /** Prints the SATBlock: the number of variables and of clauses, and, with
  * \p vlvl == 'C', the whole instance: in the DIMACS CNF format if all
  * the clauses are hard and there are no costs, otherwise in the WCNF
  * format from 2022 on, each cost being a unit soft clause and the
  * constant they leave a comment; load() reads both back, the costs as
  * soft clauses and without the constant. The clauses are printed with
  * their effective weights, a clause that is off being a soft one of weight
  * 0 [see chg_active()], which is what load() reads back, since the formats
  * have no clause that is off. */

 void print( std::ostream & output , char vlvl = 0 ) const override;

/*------------------ METHODS FOR HANDLING MODIFICATIONS --------------------*/
 /// extends Block::add_Modification() to the changes of the Objective
 /** Extends Block::add_Modification(): a change of the coefficients of the
  * Objective is brought into the physical representation, the coefficient
  * of an x becoming its cost and that of the r of a soft clause its weight,
  * with the SATBlockMod that go with them; the Modification is then passed
  * on as any other. The coefficient of the r of a clause that is off
  * becomes the weight of the clause, which stays off [see chg_active()]. */

 void add_Modification( sp_Mod mod , ChnlName chnl = 0 ) override;

/*----------- METHODS FOR MODIFYING THE PHYSICAL REPRESENTATION ------------*/
/** @name Methods for modifying the physical representation
 *
 * These methods change the physical representation of the SATBlock, and
 * the abstract one too if it has been generated, issuing the SATBlockMod
 * [see below] as \p issueMod says and the Modification of the abstract
 * representation as \p issueAMod says [see Observer::make_par()].
 *
 * chg_weights(), chg_costs() and chg_active() have the parameter type lists
 * of the methods factory [see Block], in which they are registered as
 * "SATBlock::<name>" [see static_initialization()], so that, e.g., a
 * StochasticBlock can apply a scenario to the SATBlock: the first argument
 * holds the new values, the h-th for the h-th clause or variable of the
 * Range or the Subset, and must be at least as long as it; the Subset,
 * which must have no repeated element, is consumed, and the bool says
 * whether it is ordered. Nothing is issued if nothing changes, and an
 * exception is thrown, having changed nothing, if an index or a value is
 * not valid.
 *  @{ */

 /// changes the weights of the clauses in the Range
 /** Changes the weights of the clauses in the Range \p rng, the new ones
  * being in \p NWeight, +INF making a clause hard; in the abstract
  * representation the r_c of a clause becoming hard is fixed to 0, that of
  * one becoming soft is unfixed, and the coefficients of the Objective
  * change. With a structure [see set_structure()] the weight goes to the
  * clause in the sub-Block, or to the cost of the r of a linking clause of
  * kRelaxation, which cannot turn hard or soft since its r only exists if it
  * is soft (std::logic_error). The weight of a clause that is off is kept,
  * its effective weight staying 0 until it is switched on [see
  * chg_active()]. An exception is thrown if \p NWeight is shorter than
  * \p rng or a weight is wrong [see load()]. */

 void chg_weights( MF_dbl_sp NWeight , Range rng = INFRange ,
		   ModParam issueMod = eNoBlck ,
		   ModParam issueAMod = eNoBlck );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// changes the weights of the clauses in the Subset
 /** Same as chg_weights( Range ), for the clauses in the Subset \p nms;
  * \p ordered tells if \p nms is ordered increasingly, which it is made to
  * be otherwise, together with \p NWeight. */

 void chg_weights( MF_dbl_sp NWeight , Subset && nms , bool ordered = false ,
		   ModParam issueMod = eNoBlck ,
		   ModParam issueAMod = eNoBlck );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// changes the costs of the variables in the Range
 /** Changes the costs of the variables in the Range \p rng, the new ones
  * being in \p NCost, as well as their coefficients in the Objective if it
  * has been generated; with a structure [see set_structure()] the costs go
  * to the variables of the sub-Block. An exception is thrown if \p NCost is
  * shorter than \p rng or a cost is not finite.
  *
  * The costs are also where a LagBFunction writes its Lagrangian term [see
  * add_Modification()], hence while one is attached they are the original
  * costs plus that term, and a change of the costs is read by the
  * LagBFunction as a change of the original ones; the costs of a SATBlock
  * in a Lagrangian dual are therefore better changed before the
  * LagBFunction is attached, as a StochasticBlock does when it applies a
  * scenario while deserializing. */

 void chg_costs( MF_dbl_sp NCost , Range rng = INFRange ,
		 ModParam issueMod = eNoBlck , ModParam issueAMod = eNoBlck );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// changes the costs of the variables in the Subset
 /** Same as chg_costs( Range ), for the variables in the Subset \p nms;
  * \p ordered tells if \p nms is ordered increasingly, which it is made to
  * be otherwise, together with \p NCost. */

 void chg_costs( MF_dbl_sp NCost , Subset && nms , bool ordered = false ,
		 ModParam issueMod = eNoBlck , ModParam issueAMod = eNoBlck );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// switches the clauses in the Range off or on
 /** Switches the clause i of the Range \p rng on if NActive[ i - rng.first ]
  * is 1 and off if it is 0, any other value throwing std::invalid_argument.
  * A clause that is off behaves as a soft clause of weight 0, its weight
  * being kept for when it is switched on, hence this changes the effective
  * weights of the clauses [see get_weights()] as chg_weights() does, with
  * the same SATBlockMod of type eChgWeight, the same changes() (switching a
  * hard clause off makes the feasible region grow, switching it on makes it
  * shrink, a soft one only changes the Objective), the same changes of the
  * abstract representation and of the sub-Block of a structure, and the
  * same std::logic_error for a hard linking clause of kRelaxation. A SAT
  * solver cannot be told to drop a clause, hence a :SATSolver reloads the
  * clauses when a hard one is switched off [see SATSolver.h]. */

 void chg_active( MF_int_sp NActive , Range rng = INFRange ,
		  ModParam issueMod = eNoBlck , ModParam issueAMod = eNoBlck );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// switches the clauses in the Subset off or on
 /** Same as chg_active( Range ), for the clauses in the Subset \p nms;
  * \p ordered tells if \p nms is ordered increasingly, which it is made to
  * be otherwise, together with \p NActive. */

 void chg_active( MF_int_sp NActive , Subset && nms , bool ordered = false ,
		  ModParam issueMod = eNoBlck , ModParam issueAMod = eNoBlck );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// adds the given clauses, with their weights, after the existing ones
 /** Adds the clauses in \p clauses after the existing ones, with the
  * weights in \p weights, all hard if it is empty [see load()]. In the
  * abstract representation, if it has been generated, the new r_c and
  * FRowConstraint join the dynamic groups, and the new r_c the Objective.
  * The SATBlockRngdMod issued has type
  * eAddClauses and the Range of the indices of the new clauses. With a
  * structure [see set_structure()] each clause goes to the sub-Block of its
  * group, a clause linking groups being refused (std::logic_error, with
  * nothing added). */

 void add_clauses( v_Clause && clauses , v_Weight && weights = {} ,
		   ModParam issueMod = eNoBlck ,
		   ModParam issueAMod = eNoBlck );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// adds k variables after the existing ones, of cost 0
 /** Adds \p k variables after the existing ones, i.e., the variables n to
  * n + k - 1, with cost 0 and in no clause, which the clauses added after
  * can then use [see add_clauses()]. In the abstract representation, if it
  * has been generated, their x join the dynamic group "added x" and, with
  * coefficient 0, the Objective. The SATBlockRngdMod issued has type
  * eAddVariables and the Range of the indices of the new variables. A
  * SATBlock with a structure refuses them (std::logic_error), a variable
  * having to be in a group [see set_variable_groups()]. */

 void add_variables( unsigned int k , ModParam issueMod = eNoBlck ,
		     ModParam issueAMod = eNoBlck );

/** @} ---------------------------------------------------------------------*/
/*------------------- METHODS FOR READING THE DATA BACK --------------------*/
/** @name Reading the data back
 *
 * The getters mirroring chg_weights(), chg_costs() and chg_active(), with
 * the parameter type lists of the methods factory, where they are
 * registered as "SATBlock::get_weights", "SATBlock::get_costs" and
 * "SATBlock::get_active" [see static_initialization()]: the h-th value is
 * written into the h-th element of the span, which must be at least as
 * long as the Range or the Subset, and an index out of range throws
 * std::invalid_argument.
 *  @{ */

 /// writes the weights of the clauses in \p rng, as chg_weights() gave them
 /** Writes the weights of the clauses in \p rng, those of the clauses that
  * are off included, i.e., the weights chg_weights() gave them and not the
  * effective ones of get_weights( void ). */

 void get_weights( MF_dbl_msp Weight , Range rng ) const;

 /// writes the weights of the clauses in \p nms, as chg_weights() gave them

 void get_weights( MF_dbl_msp Weight , c_Subset & nms , bool ordered = false )
  const;

 /// writes the costs of the variables in \p rng

 void get_costs( MF_dbl_msp Cost , Range rng ) const;

 /// writes the costs of the variables in \p nms

 void get_costs( MF_dbl_msp Cost , c_Subset & nms , bool ordered = false )
  const;

 /// writes 1 for the clauses in \p rng that are on, 0 for those that are off

 void get_active( MF_int_msp Active , Range rng ) const;

 /// writes 1 for the clauses in \p nms that are on, 0 for those that are off

 void get_active( MF_int_msp Active , c_Subset & nms , bool ordered = false )
  const;

/** @} ---------------------------------------------------------------------*/

/*------------------------- Methods for serializing ------------------------*/
 /// serializes the SATBlock into a netCDF group
 /** Serializes the SATBlock into a netCDF group, besides the "type"
  * attribute written by Block::serialize(), as:
  *
  * - the dimension "NumberVariables", the number n of the variables;
  *
  * - the int variables "Clauses", all the literals of all the clauses in
  *   the DIMACS convention one after the other, over the dimension
  *   "NumberLiterals", and "ClausesStart", the position in "Clauses" of the
  *   first literal of each clause, over the dimension "NumberClauses"; both
  *   are absent if there are no clauses [see serialize() in SMSTypedefs.h
  *   for the matrices with rows of different length];
  *
  * - the double variable "Weights", over the dimension "NumberClauses", the
  *   weights of the clauses, +INF for the hard ones, those of the clauses
  *   that are off included [see chg_active()]; it is absent if all the
  *   clauses are hard;
  *
  * - the byte variable "Active", over the dimension "NumberClauses", 1 for
  *   the clauses that are on and 0 for those that are off [see
  *   chg_active()]; it is absent if all the clauses are on;
  *
  * - the double variable "Costs", over the dimension "NumberVariables", the
  *   costs of the variables; it is absent if they are all 0;
  *
  * - the int variable "VariableGroups", over the dimension
  *   "NumberVariables", the groups of the variables [see
  *   set_variable_groups()]; it is absent if there are none.
  *
  * The structure is not part of it, being given by the BlockConfig [see
  * set_structure()]. */

 void serialize( netCDF::NcGroup & group ) const override;

/*---------------------- PROTECTED PART OF THE CLASS -----------------------*/

 protected:

/*--------------------------- PROTECTED METHODS ----------------------------*/
 /// checks the literals of the given clauses and removes the repeated ones
 /** Checks that the literals of the clauses in \p clauses are those of the
  * variables of the SATBlock, and removes the repeated ones. */

 void normalize_clauses( v_Clause & clauses ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// appends the given clauses after the existing ones, freeing them

 void append_clauses( v_Clause && clauses );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// checks the weights of the clauses from the first-th on

 void check_weights( unsigned int first = 0 ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// sets the ColVariable r of the i-th clause: binary, fixed if hard

 void set_violation( ColVariable & r , unsigned int i );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// sets the FRowConstraint c of the i-th clause, whose r is r

 void set_clause_constraint( FRowConstraint & c , unsigned int i ,
			     ColVariable * r );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the ColVariable r of the i-th clause, static or dynamic

 ColVariable & violation( unsigned int i );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// changes the cost of the i-th variable, in the Objective too

 void set_cost( unsigned int i , double c , ModParam issueAMod );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// the index of the clause whose r is \p r, Inf< Index >() if none

 [[nodiscard]] Index violation_index( const Variable * r ) const;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// changes the weight of the i-th clause, in the abstract representation too

 void set_clause_weight( unsigned int i , double w , ModParam issueAMod );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// gives the clauses in \p nw their new effective weights
 /** Gives each clause in \p nw, ordered by increasing index, its new
  * effective weight, in the abstract representation and in the sub-Block of
  * the structure too, and issues the SATBlockSbstMod of type eChgWeight on
  * the clauses in \p nw, reusing the memory of \p nms; nothing is done if
  * no effective weight changes, and std::logic_error is thrown, having
  * changed nothing, if a linking clause of kRelaxation would turn hard or
  * soft [see chg_weights()], with \p who, the name of the caller, in the
  * message. */

 void guts_of_chg_weights( std::vector< std::pair< Index , double > > & nw ,
			   Subset && nms , ModParam issueMod ,
			   ModParam issueAMod , const char * who );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the weight chg_weights() gave to the i-th clause

 [[nodiscard]] double base_weight( unsigned int i ) const {
  return( is_active( i ) ? v_weights[ i ] : v_off_weight[ i ] );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// builds the sub-Block of the structure \p type
 /** Builds the sub-Block of the structure \p type out of the groups of the
  * variables, throwing away the ones there were [see set_structure()]. */

 void guts_of_set_structure( int type );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the sub-SATBlock of the group g

 SATBlock & group_Block( unsigned int g ) const {
  return( *static_cast< SATBlock * >( v_Block[ g ] ) );
  }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// sets the row of the father for the k-th linking clause or copy

 void set_father_row( FRowConstraint & c , unsigned int k );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// throws away the sub-Block and the structure, back to kNoStructure

 void guts_of_reset_structure( void );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// empties the SATBlock, abstract representation included

 void guts_of_destructor( void );

/*---------------------------- PROTECTED FIELDS ----------------------------*/

 unsigned int f_n_var;     ///< number of variables

 Clauses v_clauses;        ///< the clauses, in the DIMACS convention

 v_Weight v_weights;       ///< the effective weights, +INF if hard

 /// false for the clauses that are off, empty if they are all on
 std::vector< bool > v_active;

 /// the weight of each clause that is off, as long as v_active
 v_Weight v_off_weight;

 v_Weight v_costs;         ///< the costs of the variables

 std::vector< ColVariable > v_x;     ///< the ColVariable x of the variables

 std::vector< ColVariable > v_r;     ///< the static ColVariable r

 std::list< ColVariable > l_r;       ///< the dynamic ColVariable r

 std::list< ColVariable > l_x;       ///< the dynamic ColVariable x

 /// the ColVariable x in l_x, in the order of their variables
 std::vector< ColVariable * > v_added_x;

 /// the index of the variable of each ColVariable in l_x
 std::unordered_map< const Variable * , unsigned int > m_added_x;

 std::vector< FRowConstraint > v_c;  ///< the static rows of the clauses

 std::list< FRowConstraint > l_c;    ///< the dynamic rows of the clauses

 FRealObjective f_obj;     ///< the weight of the violated soft clauses

 std::vector< int > v_group;  ///< the group of each variable, if any

 int f_structure;          ///< the structure, a structure_type value

 bool f_x_only = false;    ///< if only the x have been generated

 /// the index of each variable in the sub-Block of its group
 std::vector< unsigned int > v_local;

 /// true for the clauses that link groups, in the current structure
 std::vector< bool > v_clause_linking;

 /// the group of each clause: the one it belongs to, the one it goes to if
 /// linking with kDecomposition, the one having its r if linking and soft
 /// with kRelaxation, -1 if linking and hard with kRelaxation
 std::vector< int > v_clause_group;

 /// the index in the sub-Block of the group of each clause: of the clause,
 /// or of its r if linking and soft with kRelaxation
 std::vector< unsigned int > v_clause_local;

 /// the rows of the father: the linking clauses with kRelaxation, in their
 /// order, and the equalities between the copies and the originals with
 /// kDecomposition, in the order of v_copies
 std::vector< FRowConstraint > v_link_c;

 /// with kRelaxation the linking clauses, in the order of v_link_c
 std::vector< unsigned int > v_link_clause;

 /// with kDecomposition the copies: the group, the variable copied and the
 /// index of the copy in the sub-Block of the group
 std::vector< std::tuple< unsigned int , unsigned int , unsigned int > >
  v_copies;

 unsigned char AR;     ///< bit-wise coded: what abstract is there

 static constexpr unsigned char HasVar = 1;
 ///< first bit of AR == 1 if the Variable have been constructed
 static constexpr unsigned char HasObj = 2;
 ///< second bit of AR == 1 if the Objective has been constructed
 static constexpr unsigned char HasCns = 4;
 ///< third bit of AR == 1 if the Constraint have been constructed

/*----------------------- PRIVATE PART OF THE CLASS ------------------------*/

 private:

/*---------------------------- PRIVATE METHODS -----------------------------*/

 /// registers the methods of the SATBlock in the methods factory

 static void static_initialization( void );

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

 SMSpp_insert_in_factory_h;  // insert SATBlock in the Block factory

/*--------------------------------------------------------------------------*/

 };  // end( class( SATBlock ) )

/*--------------------------------------------------------------------------*/
/*--------------------------- CLASS SATBlockMod ----------------------------*/
/*--------------------------------------------------------------------------*/
/// derived class from Modification for the changes of a SATBlock
/** Derived class from Modification for the changes of the physical
 * representation of a SATBlock: its type says what has changed, and the
 * derived classes SATBlockRngdMod and SATBlockSbstMod which clauses (or
 * which variables, for eChgCost). */

class SATBlockMod : public Modification
{
/*----------------------- PUBLIC PART OF THE CLASS -------------------------*/

 public:

/*------------------------------ PUBLIC TYPES ------------------------------*/
 /// the types of SATBlockMod

 enum SATBlock_mod_type {
  eChgWeight = 0 ,  ///< the weights of some clauses have changed
  eAddClauses ,     ///< some clauses have been added
  eChgCost ,        ///< the costs of some variables have changed
  eAddVariables     ///< some variables have been added
  };

 /// what a Modification of the given type changes
 /** What a Modification of the given type changes of the model [see
  * Modification::ModConcern], which is what changes() says and what the
  * methods that issue it ask before issuing it [see
  * Observer::issue_pmod()]: the costs of the variables are the Objective,
  * and so are the weights of the clauses, except that a clause turning hard
  * (weight +INF) makes the feasible region shrink and one turning soft makes
  * it grow: the type says that both may happen, and chg_weights() says
  * which do when it knows the old weights; adding clauses makes the feasible
  * region shrink, and adding variables may change anything. */

 static ModConcern changes_of( int type ) {
  switch( type ) {
   case( eChgWeight ):
    return( ePhysObj | eModCnsSide | eRegnShrink | eRegnGrow );
   case( eChgCost ):
    return( ePhysObj );
   case( eAddClauses ):
    return( eModPhys | eModCnsSet | eRegnShrink );
   case( eAddVariables ):
    return( eModPhys | eEffAny );
   default:
    return( eModPhys | eEffAny );
   }
  }

/*------------------------ CONSTRUCTOR & DESTRUCTOR ------------------------*/
 /// constructor: takes the SATBlock and the type

 SATBlockMod( SATBlock * const fblock , int type )
  : Modification( changes_of( type ) ) ,
    f_Block( fblock ) , f_type( type ) {}

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// destructor, does nothing

 ~SATBlockMod() override = default;

/*----------------------- PUBLIC METHODS OF THE CLASS ----------------------*/
 /// returns the SATBlock the SATBlockMod refers to

 Block * get_Block( void ) const override { return( f_Block ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the type of the SATBlockMod

 [[nodiscard]] int type( void ) const { return( f_type ); }

/*---------------------- PROTECTED PART OF THE CLASS -----------------------*/

 protected:

/*--------------------------- PROTECTED METHODS ----------------------------*/
 /// prints the SATBlockMod

 void print( std::ostream & output ) const override {
  output << "SATBlockMod[" << this << "]: ";
  switch( f_type ) {
   case( eChgWeight ):  output << "change weights "; break;
   case( eAddClauses ): output << "add clauses "; break;
   case( eChgCost ):    output << "change costs "; break;
   case( eAddVariables ): output << "add variables "; break;
   default:             output << "type " << f_type << " ";
   }
  }

/*---------------------------- PROTECTED FIELDS ----------------------------*/

 SATBlock * f_Block;  ///< the SATBlock the SATBlockMod refers to

 int f_type;          ///< the type of the SATBlockMod

/*--------------------------------------------------------------------------*/

 };  // end( class( SATBlockMod ) )

/*--------------------------------------------------------------------------*/
/*------------------------- CLASS SATBlockRngdMod --------------------------*/
/*--------------------------------------------------------------------------*/
/// derived from SATBlockMod for the changes of a Range of clauses

class SATBlockRngdMod : public SATBlockMod
{
/*----------------------- PUBLIC PART OF THE CLASS -------------------------*/

 public:

/*------------------------ CONSTRUCTOR & DESTRUCTOR ------------------------*/
 /// constructor: takes the SATBlock, the type and the Range

 SATBlockRngdMod( SATBlock * const fblock , int type , Block::Range rng )
  : SATBlockMod( fblock , type ) , f_rng( rng ) {}

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// destructor, does nothing

 ~SATBlockRngdMod() override = default;

/*----------------------- PUBLIC METHODS OF THE CLASS ----------------------*/
 /// returns the Range of the clauses

 [[nodiscard]] Block::c_Range & rng( void ) const { return( f_rng ); }

/*---------------------- PROTECTED PART OF THE CLASS -----------------------*/

 protected:

/*--------------------------- PROTECTED METHODS ----------------------------*/
 /// prints the SATBlockRngdMod

 void print( std::ostream & output ) const override {
  SATBlockMod::print( output );
  output << "[ " << f_rng.first << ", " << f_rng.second << " )" << std::endl;
  }

/*---------------------------- PROTECTED FIELDS ----------------------------*/

 Block::Range f_rng;  ///< the Range of the clauses

/*--------------------------------------------------------------------------*/

 };  // end( class( SATBlockRngdMod ) )

/*--------------------------------------------------------------------------*/
/*------------------------- CLASS SATBlockSbstMod --------------------------*/
/*--------------------------------------------------------------------------*/
/// derived from SATBlockMod for the changes of a Subset of clauses

class SATBlockSbstMod : public SATBlockMod
{
/*----------------------- PUBLIC PART OF THE CLASS -------------------------*/

 public:

/*------------------------ CONSTRUCTOR & DESTRUCTOR ------------------------*/
 /// constructor: takes the SATBlock, the type and the Subset, "consumed"

 SATBlockSbstMod( SATBlock * const fblock , int type , Block::Subset && nms )
  : SATBlockMod( fblock , type ) , f_nms( std::move( nms ) ) {}

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// destructor, does nothing

 ~SATBlockSbstMod() override = default;

/*----------------------- PUBLIC METHODS OF THE CLASS ----------------------*/
 /// returns the Subset of the clauses, ordered increasingly

 [[nodiscard]] Block::c_Subset & nms( void ) const { return( f_nms ); }

/*---------------------- PROTECTED PART OF THE CLASS -----------------------*/

 protected:

/*--------------------------- PROTECTED METHODS ----------------------------*/
 /// prints the SATBlockSbstMod

 void print( std::ostream & output ) const override {
  SATBlockMod::print( output );
  output << "(# " << f_nms.size() << ")" << std::endl;
  }

/*---------------------------- PROTECTED FIELDS ----------------------------*/

 Block::Subset f_nms;  ///< the Subset of the clauses

/*--------------------------------------------------------------------------*/

 };  // end( class( SATBlockSbstMod ) )

/*--------------------------------------------------------------------------*/
/*-------------------------- CLASS SATBlockChange --------------------------*/
/*--------------------------------------------------------------------------*/
/// a Change fixing or unfixing some ColVariable x of a SATBlock
/** A SATBlockChange of type eFixX fixes the ColVariable x of the given
 * indices at the given values (true if larger than 1/2), and one of type
 * eUnfixX unfixes them [see Variable::is_fixed()]; the abstract variables of
 * the SATBlock are generated if they are not there. A fixing is what a
 * branching on the SATBlock does, and a :Solver of the SATBlock that reads
 * the fixed x, such as the SATSolver through its assumptions, sees it.
 *
 * With doUndo, apply() returns the SATBlockChange that brings the x back,
 * i.e., one of type eUnfixX after eFixX, and one of type eFixX at the
 * previous values after eUnfixX; fixing a variable already fixed, or
 * unfixing one that is not, throws, since the undo could not tell it.
 *
 * In netCDF a SATBlockChange is a group with, besides the "type" of every
 * Change, the attribute "SATBlockChange_type" and the variables "Index" and
 * "Value" along the dimension "NumVar" (the latter not there for eUnfixX). */

class SATBlockChange : public Change
{
/*----------------------- PUBLIC PART OF THE CLASS -------------------------*/

 public:

/*------------------------------ PUBLIC TYPES ------------------------------*/
 /// the types of SATBlockChange

 enum SATBlock_chg_type {
  eFixX = 0 ,  ///< fix some x at the given values
  eUnfixX ,    ///< unfix some x
  eEmpty       ///< nothing, for the factory
  };

/*------------------------ CONSTRUCTOR & DESTRUCTOR ------------------------*/
 /// constructor: takes the type, the indices and the values, "consumed"

 explicit SATBlockChange( int type = eEmpty , Block::Subset && nms = {} ,
			  std::vector< double > && values = {} )
  : f_type( type ) , f_nms( std::move( nms ) ) ,
    f_values( std::move( values ) ) {}

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// destructor, does nothing

 ~SATBlockChange() override = default;

/*----------------------- PUBLIC METHODS OF THE CLASS ----------------------*/
 /// applies the SATBlockChange to a SATBlock, returning the undo if asked

 Change * apply( Block * block , bool doUndo = false ,
		 ModParam issueMod = eNoBlck ,
		 ModParam issueAMod = eNoBlck ) override;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// reads the SATBlockChange out of a netCDF group

 void deserialize( const netCDF::NcGroup & group ) override;

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// writes the SATBlockChange into a netCDF group

 void serialize( netCDF::NcGroup & group ) const override;

 using Change::serialize;  // keep the other serialize() visible

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the type of the SATBlockChange

 [[nodiscard]] int type( void ) const { return( f_type ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the indices of the x

 [[nodiscard]] Block::c_Subset & nms( void ) const { return( f_nms ); }

/*- - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */
 /// returns the values of the x (for eFixX)

 [[nodiscard]] const std::vector< double > & values( void ) const {
  return( f_values );
  }

/*---------------------- PROTECTED PART OF THE CLASS -----------------------*/

 protected:

/*--------------------------- PROTECTED METHODS ----------------------------*/
 /// prints the SATBlockChange

 void print( std::ostream & output ) const override {
  output << "SATBlockChange[" << this << "]: "
	 << ( f_type == eFixX ? "fix " : ( f_type == eUnfixX ? "unfix "
							     : "empty " ) )
	 << f_nms.size() << " x" << std::endl;
  }

/*---------------------------- PROTECTED FIELDS ----------------------------*/

 int f_type;                      ///< the type

 Block::Subset f_nms;             ///< the indices of the x

 std::vector< double > f_values;  ///< the values of the x (for eFixX)

/*------------------------ PRIVATE PART OF THE CLASS -----------------------*/

 private:

/*---------------------------- PRIVATE FIELDS ------------------------------*/

 SMSpp_insert_in_factory_h;

/*--------------------------------------------------------------------------*/

 };  // end( class( SATBlockChange ) )

/** @} end( group( SATBlock_CLASSES ) ) */

/*--------------------------------------------------------------------------*/

 }  // end( namespace SMSpp_di_unipi_it )

/*--------------------------------------------------------------------------*/

#endif  /* SATBlock.h included */

/*--------------------------------------------------------------------------*/
/*-------------------------- End File SATBlock.h ---------------------------*/
/*--------------------------------------------------------------------------*/
