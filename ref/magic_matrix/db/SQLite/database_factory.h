#ifndef MAGIC_MATRIX_DATABASE_FACTORY_H
#define MAGIC_MATRIX_DATABASE_FACTORY_H


namespace magic_matrix
{
	namespace db
	{
		class abstract_database;
		class database_factory
		{
		public:
			database_factory();
			~database_factory();
			static abstract_database* create(const char* dbType);
			static abstract_database* create(const char* dbType, const char* connString);

		};

	}
}


#endif